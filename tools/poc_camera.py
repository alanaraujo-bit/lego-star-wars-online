"""PoC da etapa 4: câmera segue só o jogador local e sem a "parede invisível" — patch REVERSÍVEL
só na memória do processo.

Nunca toca em arquivo do jogo. Cada patch confere os bytes originais antes de escrever e o comando
`off` devolve tudo ao original. Ao fechar o jogo, nada fica.

  python tools/poc_camera.py on [--slot 0|1] [nomes]   aplica (slot seguido pela câmera, padrão 0 = P1)
  python tools/poc_camera.py off [nomes]               restaura os bytes originais
  python tools/poc_camera.py status                    mostra o estado de cada patch

Patches (VA; exe sem ASLR, base 0x400000; ver research/09-poc-camera.md):
  limite  0x415770  FUN_00415770 (limite de tela entre jogadores humanos) vira `ret` imediato.
  camera  0x40B6D3  no modo 1 de FUN_0040ade0, as duas leituras do "foco forçado" [0x7F3B14]
          0x40B9FA  (`mov eax, [0x7F3B14]`, A1 14 3B 7F 00) viram `mov eax, slot` (B8 slot 00 00 00).
                    O laço que junta os alvos da câmera aceita só esse slot, e o solver FUN_00541e60
                    recebe 1 alvo. A variável global [0x7F3B14] não muda (o resto do jogo a usa).
"""
import ctypes, os, sys
sys.path.insert(0, os.path.dirname(__file__))
import gamectl as g

LEITURA_FOCO = bytes.fromhex('A1143B7F00')


def patches(slot):
    foco = b'\xB8' + int(slot).to_bytes(4, 'little')
    return {
        'limite': [(0x415770, bytes.fromhex('83EC14'), bytes.fromhex('C3EC14'))],
        'camera': [(0x40B6D3, LEITURA_FOCO, foco), (0x40B9FA, LEITURA_FOCO, foco)],
    }


def estado(p, sitios):
    est = []
    for va, orig, novo in sitios:
        cur = p.rd(va, len(orig))
        if cur == orig: est.append('original')
        elif cur == novo: est.append('aplicado')
        elif sitios is not None and cur[:1] == b'\xB8' and orig == LEITURA_FOCO:
            est.append(f'aplicado (slot {int.from_bytes(cur[1:], "little")})')
        else: est.append(f'DESCONHECIDO ({cur.hex()})')
    return est


def escrever(p, va, data):
    p.wr(va, data)
    g.k32.FlushInstructionCache(ctypes.c_void_p(p.hw), ctypes.c_void_p(va), len(data))


def main(a):
    a = a[1:]
    if not a or a[0] not in ('on', 'off', 'status'):
        print(__doc__); return 1
    cmd = a.pop(0); slot = 0
    if '--slot' in a:
        i = a.index('--slot'); slot = int(a[i + 1]); del a[i:i + 2]
    tab = patches(slot); nomes = a or list(tab)
    p = g.WProc()
    for n in nomes:
        sitios = tab[n]; est = estado(p, sitios)
        if cmd != 'status':
            if any(e.startswith('DESCONHECIDO') for e in est):
                print(f'{n}: bytes inesperados, nada escrito: {est}'); continue
            for (va, orig, novo), e in zip(sitios, est):
                if cmd == 'on': escrever(p, va, novo)          # também troca o slot se já aplicado
                elif e != 'original': escrever(p, va, orig)
        print(f'{n:7} ' + '  '.join(f'{va:#x} {e}' for (va, _, _), e in zip(sitios, estado(p, sitios))))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
