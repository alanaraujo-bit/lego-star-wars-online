"""Par de teste do protocolo de rede do LSW Online (docs/rede.md), sem o jogo.

Fala o mesmo protocolo da DLL (src/mod/net.c) e faz o papel do outro jogador: entra numa sala do jogo
(client) ou abre uma (host). O "jogador" daqui anda em círculo em volta do P1 que o jogo manda, na mesma
fase, então no jogo o P2 local (boneco do remoto) orbita o P1 — dá para ver a interpolação.

    python tools/netpeer.py client 127.0.0.1:7777 [opções]
    python tools/netpeer.py client 1A2B3-C4D5E [opções]          (código de sala)
    python tools/netpeer.py host [--port 7777] [--bind 127.0.0.1] [opções]
    python tools/netpeer.py sala 192.168.0.5:7777 | sala 1A2B3-C4D5E

Opções: --name NOME  --raio 3.0  --hz 30  --perda 0.1 (fração de snapshots descartados)
        --parado (fica no centro, sem analógico)  --botao 8 --a-cada 2 (aperta o botão HEX a cada N s)
        --fase N (índice de levels.txt que este par diz estar; padrão: o mesmo do jogo)
        --evento 2 (manda um aviso EV_TEXT pelo canal confiável a cada N s; --perda também o afeta)
        --personagem 12,15 --troca-a-cada 5 (char_id anunciado; com lista, troca a cada N s)
        --vida 4 --golpe-a-cada 3 (perde 1 coração a cada N s com EV_HP; em 0, renasce 1,5 s depois)
        --golpe-inimigo 67,5.3,0,0.5 --golpe-apos 5 (manda um EV_DMG: mata o inimigo char 67 mais perto de (x,y,z))
        --pausa-a-cada 20 --pausa-dura 4 (o boneco "abre o menu de pausa": flag SNAP_PAUSED)
        --pede-troca-a-cada 3 (pede troca com o outro jogador, EV_SWAP; com os dois pedidos em 2,5 s, assume o personagem dele)
        --jitter 40 (atraso aleatório extra em ms)  --segundos N  --hash-errado
        --exe CAMINHO (exe cujo SHA-256 vai no HELLO; padrão: cópia de trabalho)
"""
import argparse, hashlib, heapq, math, os, random, socket, struct, sys, time

MAGIC, PROTO = 0x4F57534C, 2
HELLO, WELCOME, REJECT, SNAP, PING, PONG, EVT, ACK = range(1, 9)
EV_HP, EV_SWAP, EV_DMG = 2, 3, 4
EV_TEXT = 1
HDR = struct.Struct('<IBBHI')                      # magic, proto, type, rsv, session
SNAPF = struct.Struct('<IIIHHhbB3f3fIIHBBhH')      # NetSnap, 60 bytes (proto 2: + input e fase)
REASONS = {1: 'exe diferente (hash)', 2: 'versão do protocolo', 3: 'sala cheia'}
B32 = '0123456789ABCDEFGHJKMNPQRSTVWXYZ'
EXE = r'C:\Games\LEGO Star Wars - work\LEGOStarWarsSaga.exe'
assert SNAPF.size == 60

def room_encode(ip, port):
    v = (struct.unpack('>I', socket.inet_aton(ip))[0] << 16) | port
    t = ''.join(B32[(v >> (5 * (9 - i))) & 31] for i in range(10))
    return t[:5] + '-' + t[5:]

def room_decode(code):
    v, n = 0, 0
    for ch in code.upper():
        if ch in '- ': continue
        ch = {'O': '0', 'I': '1', 'L': '1'}.get(ch, ch)
        if ch not in B32: return None
        v, n = v * 32 + B32.index(ch), n + 1
    if n != 10 or v >> 48: return None
    return socket.inet_ntoa(struct.pack('>I', v >> 16)), v & 0xFFFF

def target(s, port):
    if '.' not in s:
        r = room_decode(s)
        if r: return r
    host, _, p = s.partition(':')
    return socket.gethostbyname(host), int(p or port)

class Peer:
    def __init__(a, args):
        a.args, a.host = args, args.modo == 'host'
        a.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        if hasattr(socket, 'SIO_UDP_CONNRESET'): a.sock.ioctl(socket.SIO_UDP_CONNRESET, False)
        a.sock.bind((args.bind, args.port if a.host else 0)); a.sock.setblocking(False)
        sha = hashlib.sha256(open(args.exe, 'rb').read()).digest()
        a.sha = bytes(32) if args.hash_errado else sha
        a.peer = None if a.host else target(args.alvo, args.port)
        a.session = 0 if a.host else random.getrandbits(32)
        a.connected, a.last_rx, a.last_hello, a.last_ping, a.seq = False, 0, 0, 0, 0
        a.remote = None; a.rtt = 0; a.rx = a.tx = a.dropped = 0; a.angle = 0.0
        a.t0 = time.monotonic(); a.outq = []
        a.peer_name = ''
        a.last_press, a.press_seq, a.center, a.yaw0, a.jump_t = time.monotonic(), 0, None, 0, -9.0
        a.rx_expect, a.ev_id, a.evq, a.ev_sent, a.last_ev, a.ev_tx, a.ev_rx = 1, 1, [], 0, 0, 0, 0
        a.chars = [int(c) for c in args.personagem.split(',')] if args.personagem else []
        a.char_i, a.last_swap, a.hp, a.last_hit, a.dead_t = 0, time.monotonic(), args.vida, time.monotonic(), None
        a.my_req, a.their_req, a.last_req = 0.0, 0.0, time.monotonic()
        a.npc_hit = [float(v) for v in args.golpe_inimigo.split(',')] if args.golpe_inimigo else None
        a.npc_t0 = None
        a.t0, a.was_paused, a.saw_pause = time.monotonic(), False, False
        a.auto_lvl, a.auto_char = None, -1

    def now(a): return int((time.monotonic() - a.t0) * 1000)

    def level(a, r):
        if a.args.fase is not None: return a.args.fase
        return r[19] if r else -1

    def char_hp(a, r):
        """personagem e vida anunciados (--personagem/--troca-a-cada, --vida/--golpe-a-cada)"""
        mono = time.monotonic()
        if a.chars and a.args.troca_a_cada and mono - a.last_swap >= a.args.troca_a_cada and len(a.chars) > 1:
            a.last_swap = mono                         # como no jogo: não dá para trocar para o personagem do outro jogador
            for _ in a.chars:
                a.char_i = (a.char_i + 1) % len(a.chars)
                if a.chars[a.char_i] != r[5]: break
            print(f'troca para o personagem {a.chars[a.char_i]}', flush=True)
        if a.args.pede_troca_a_cada and mono - a.last_req >= a.args.pede_troca_a_cada:
            a.last_req = a.my_req = mono
            a.evq.append((a.ev_id, EV_SWAP, b'')); a.ev_id = (a.ev_id + 1) & 0xFFFF; a.ev_tx += 1
            print('pede troca com o outro jogador', flush=True)
        if a.my_req and a.their_req and abs(a.my_req - a.their_req) < 2.5:
            a.my_req = a.their_req = 0.0
            a.chars, a.char_i = [a.their_char], 0
            print(f'troca entre jogadores: agora sou o personagem {a.their_char}', flush=True)
        if a.npc_hit:
            if a.npc_t0 is None: a.npc_t0 = mono
            if mono - a.npc_t0 >= a.args.golpe_apos:
                c, x, y, z = a.npc_hit; a.npc_hit = None
                a.evq.append((a.ev_id, EV_DMG, struct.pack('<hBBI3fI', int(c), 1, 0, 0x90C, x, y, z, 0)))
                a.ev_id = (a.ev_id + 1) & 0xFFFF; a.ev_tx += 1
                print(f'golpe no inimigo {int(c)} em ({x}, {y}, {z})', flush=True)
        if not a.chars and a.auto_lvl != r[2]:     # sem --personagem: o do P1 do jogo ao entrar na fase, fixo
            a.auto_lvl, a.auto_char = r[2], r[5]
        ch = a.chars[a.char_i] if a.chars else a.auto_char
        if a.hp is None: return ch, r[6]
        if a.dead_t is not None and mono - a.dead_t >= 1.5:
            a.dead_t = None; a.hp = a.args.vida; a.last_hit = mono; print('renasce', flush=True)
        if a.args.golpe_a_cada and a.dead_t is None and mono - a.last_hit >= a.args.golpe_a_cada:
            a.last_hit = mono; before = a.hp; a.hp -= 1
            a.evq.append((a.ev_id, EV_HP, bytes([before, a.hp]))); a.ev_id = (a.ev_id + 1) & 0xFFFF; a.ev_tx += 1
            print(f'golpe: vida {before} -> {a.hp}', flush=True)
            if a.hp <= 0: a.dead_t = mono
        return ch, a.hp

    def events(a, now):
        """Canal confiável: gera avisos (--evento) e reenvia os pendentes a cada 60 ms."""
        if a.args.evento and now - a.last_ev >= a.args.evento * 1000:
            a.last_ev = now; txt = f'aviso {a.ev_id} do netpeer'.encode()
            a.evq.append((a.ev_id, EV_TEXT, txt)); a.ev_id = (a.ev_id + 1) & 0xFFFF; a.ev_tx += 1
        if a.evq and now - a.ev_sent >= 60:
            body = b''.join(struct.pack('<HBB', i, t, len(x)) + x for i, t, x in a.evq[:20])
            a.send(a.hdr(EVT) + bytes([min(len(a.evq), 20)]) + body, a.peer); a.ev_sent = now

    def send(a, data, addr, snap=False):
        if (snap or data[5] == EVT) and random.random() < a.args.perda: a.dropped += 1; return
        delay = random.uniform(0, a.args.jitter) / 1000 if a.args.jitter else 0
        heapq.heappush(a.outq, (time.monotonic() + delay, id(data), data, addr))

    def flush(a):
        while a.outq and a.outq[0][0] <= time.monotonic():
            _, _, d, addr = heapq.heappop(a.outq); a.sock.sendto(d, addr); a.tx += 1

    def hdr(a, t, session=None): return HDR.pack(MAGIC, PROTO, t, 0, a.session if session is None else session)

    def on(a, d, frm):
        if len(d) < HDR.size: return
        magic, proto, t, _, sess = HDR.unpack_from(d)
        if magic != MAGIC or proto != PROTO: return
        a.rx += 1; same = frm == a.peer; now = a.now()
        if t == HELLO and a.host:
            sha, name = d[12:44], d[56:72].split(b'\0')[0].decode(errors='replace')
            if sha != a.sha:
                a.send(a.hdr(REJECT, sess) + b'\x01', frm); print('HELLO recusado: hash diferente'); return
            if not same or sess != a.session or not a.connected:
                print(f'cliente {name} {frm} entrou, sessão {sess:08x}')
                a.peer, a.session, a.peer_name, a.remote = frm, sess, name, None
                a.rx_expect, a.ev_id, a.evq = 1, 1, []
            a.connected, a.last_rx = True, now
            a.send(a.hdr(WELCOME) + a.args.name.encode()[:15].ljust(16, b'\0'), frm)
        elif not same or sess != a.session: return
        elif t == WELCOME and not a.host:
            a.last_rx = now
            if not a.connected:
                a.connected = True; a.peer_name = d[12:28].split(b'\0')[0].decode(errors='replace')
                a.rx_expect, a.ev_id, a.evq = 1, 1, []
                print(f'conectado ao host {a.peer_name} {a.peer}')
        elif t == REJECT and not a.host:
            print('recusado pelo host:', REASONS.get(d[12], d[12])); a.rejected = d[12]
        elif t == SNAP:
            a.last_rx = now; a.remote = SNAPF.unpack_from(d, 12)
        elif t == PING:
            a.last_rx = now; a.send(a.hdr(PONG) + d[12:16], frm)
        elif t == EVT:                               # entrega em ordem e confirma (ack cumulativo)
            a.last_rx = now; q, cnt = 13, d[12]
            for _ in range(cnt):
                eid, et, ln = struct.unpack_from('<HBB', d, q); data = d[q + 4:q + 4 + ln]; q += 4 + ln
                if eid == a.rx_expect:
                    a.rx_expect = (a.rx_expect + 1) & 0xFFFF; a.ev_rx += 1
                    print(f'evento {eid} tipo {et}: {data.decode(errors="replace") if et == EV_TEXT else data.hex()}', flush=True)
                    if et == EV_SWAP:                      # personagem do outro antes de ele trocar
                        a.their_req, a.their_char = time.monotonic(), (a.remote[5] if a.remote else -1)
                elif ((eid - a.rx_expect) & 0xFFFF) < 0x8000 and eid != getattr(a, 'ooo', None):
                    a.ooo = eid; print(f'evento fora de ordem: id {eid}, esperado {a.rx_expect}', flush=True)
            a.send(a.hdr(ACK) + struct.pack('<H', a.rx_expect), frm)
        elif t == ACK:
            a.last_rx = now; nxt = struct.unpack_from('<H', d, 12)[0]
            a.evq = [e for e in a.evq if ((e[0] - nxt) & 0xFFFF) < 0x8000]     # ids < nxt confirmados
        elif t == PONG:
            a.last_rx = now; a.rtt = now - struct.unpack_from('<I', d, 12)[0]

    def my_snap(a, dt):
        a.seq += 1
        r = a.remote
        if not r or not (r[3] & 1):
            return SNAPF.pack(a.seq, a.now(), r[2] if r else 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                              a.level(r), 0)
        mono = time.monotonic()
        if a.args.a_cada and mono - a.last_press >= a.args.a_cada:
            a.last_press = mono; a.press_seq = (a.press_seq + 1) & 0xFF
            print(f'aperta {a.args.botao:#x} (lote {a.press_seq})', flush=True)
            if a.args.botao & 0x40: a.jump_t = mono          # 0x40 = pulo: simula o arco no y
        btn = int(a.args.botao)
        ch, hp = a.char_hp(r)
        fl = 1
        if a.args.pausa_a_cada:                      # pausa por --pausa-dura s a cada --pausa-a-cada s
            ph = (mono - a.t0) % (a.args.pausa_a_cada + a.args.pausa_dura)
            if ph >= a.args.pausa_a_cada: fl |= 2
            if bool(fl & 2) != a.was_paused:
                a.was_paused = bool(fl & 2); print('pausa' if a.was_paused else 'volta da pausa', flush=True)
        if r[3] & 2 and not a.saw_pause: print('o jogo pausou', flush=True)
        if not (r[3] & 2) and a.saw_pause: print('o jogo saiu da pausa', flush=True)
        a.saw_pause = bool(r[3] & 2)
        t = mono - a.jump_t
        jy, jvy = (2.3 * t - 2.875 * t * t, 2.3 - 5.75 * t) if 0 <= t <= 0.8 else (0.0, 0.0)
        if a.args.parado:
            if not a.center or a.center[3] != r[2]:          # recentra ao lado do P1 a cada fase nova
                a.center = (r[8] + a.args.raio, r[9], r[10], r[2])
            cx, cy, cz, _ = a.center
            return SNAPF.pack(a.seq, a.now(), r[2], fl, a.yaw0, ch, hp, 0, cx, cy + jy, cz, 0, jvy, 0,
                              0, btn, a.yaw0, 0, a.press_seq, a.level(r), 0)
        w = 1.0                                     # rad/s
        a.angle += w * dt
        cx, cy, cz = r[8], r[9], r[10]
        R = a.args.raio
        x, z = cx + R * math.cos(a.angle), cz + R * math.sin(a.angle)
        vx, vz = -R * w * math.sin(a.angle), R * w * math.cos(a.angle)
        yaw = int((math.atan2(vx, vz) / (2 * math.pi)) * 65536) & 0xFFFF
        return SNAPF.pack(a.seq, a.now(), r[2], fl, yaw, ch, hp, 0, x, cy + jy, z, vx, jvy, vz,
                          0, btn, yaw, 255, a.press_seq, a.level(r), 0)

    def run(a):
        a.rejected = 0
        if a.host:
            print(f'host em {a.args.bind}:{a.args.port}, sala {room_encode(a.args.bind if a.args.bind != "0.0.0.0" else "127.0.0.1", a.args.port)}')
        interval, next_snap, last_print, last_t = 1 / a.args.hz, time.monotonic(), 0, time.monotonic()
        end = time.monotonic() + a.args.segundos if a.args.segundos else None
        while not end or time.monotonic() < end:
            while True:
                try: d, frm = a.sock.recvfrom(512)
                except (BlockingIOError, ConnectionResetError): break
                a.on(d, frm)
            now = a.now(); mono = time.monotonic()
            if a.connected and now - a.last_rx > 3000:
                print('sem resposta, conexão caiu'); a.connected = False
                if not a.host: a.session = random.getrandbits(32)
            if not a.host and not a.connected and a.rejected not in (1, 2) and now - a.last_hello >= 500:
                pkt = a.hdr(HELLO) + a.sha + b'netpeer'.ljust(12, b'\0') + a.args.name.encode()[:15].ljust(16, b'\0')
                a.sock.sendto(pkt, a.peer); a.tx += 1; a.last_hello = now
            if a.connected and mono >= next_snap:
                a.send(a.hdr(SNAP) + a.my_snap(mono - last_t), a.peer, snap=True); last_t = mono
                next_snap += interval
                if next_snap < mono: next_snap = mono + interval
            if a.connected: a.events(now)
            if a.connected and now - a.last_ping >= 1000:
                a.send(a.hdr(PING) + struct.pack('<I', now), a.peer); a.last_ping = now
            a.flush()
            if mono - last_print >= 1:
                last_print = mono
                r = a.remote
                pos = f'({r[8]:.2f}, {r[9]:.2f}, {r[10]:.2f}) fase {r[2]:08x} jogador {r[3] & 1}' if r else '-'
                print(f'{"conectado" if a.connected else "desconectado"}  rtt {a.rtt} ms  rx {a.rx} tx {a.tx} '
                      f'descartados {a.dropped}  eventos {a.ev_tx}/{a.ev_rx} pendentes {len(a.evq)}  remoto {pos}', flush=True)
            time.sleep(0.002)

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('modo', choices=['client', 'host', 'sala'])
    ap.add_argument('alvo', nargs='?', default='')
    ap.add_argument('--port', type=int, default=7777)
    ap.add_argument('--bind', default='127.0.0.1')
    ap.add_argument('--name', default='netpeer')
    ap.add_argument('--raio', type=float, default=3.0)
    ap.add_argument('--hz', type=float, default=30)
    ap.add_argument('--perda', type=float, default=0.0)
    ap.add_argument('--jitter', type=float, default=0.0)
    ap.add_argument('--segundos', type=float, default=0)
    ap.add_argument('--hash-errado', action='store_true')
    ap.add_argument('--exe', default=EXE)
    ap.add_argument('--parado', action='store_true')
    ap.add_argument('--fase', type=int, default=None)
    ap.add_argument('--evento', type=float, default=0)
    ap.add_argument('--botao', type=lambda v: int(v, 16), default=0)
    ap.add_argument('--a-cada', type=float, default=0)
    ap.add_argument('--personagem', default='')
    ap.add_argument('--troca-a-cada', type=float, default=0)
    ap.add_argument('--vida', type=int, default=None)
    ap.add_argument('--golpe-a-cada', type=float, default=0)
    ap.add_argument('--pede-troca-a-cada', type=float, default=0)
    ap.add_argument('--golpe-inimigo', default='')
    ap.add_argument('--pausa-a-cada', type=float, default=0)
    ap.add_argument('--pausa-dura', type=float, default=4)
    ap.add_argument('--golpe-apos', type=float, default=5)
    args = ap.parse_args()
    if args.modo == 'sala':
        r = room_decode(args.alvo) if '.' not in args.alvo else None
        if r: print(f'{args.alvo} = {r[0]}:{r[1]}')
        else:
            ip, port = target(args.alvo, args.port); print(f'{ip}:{port} = {room_encode(ip, port)}')
        return
    if args.modo == 'client' and not args.alvo: ap.error('client precisa de IP[:porta] ou código de sala')
    Peer(args).run()

if __name__ == '__main__':
    main()
