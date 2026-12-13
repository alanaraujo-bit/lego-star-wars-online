# Checklist de teste em 2 PCs (Etapa 8)

Roteiro rápido para testar o mod entre dois computadores reais (host + cliente) e coletar diagnóstico caso algo dessincronize.

## 1. Preparação

1. Gere o pacote: `powershell -ExecutionPolicy Bypass -File tools\pacote.ps1` → cria `build\lsw-online-<versao>.zip`.
2. **PC do amigo**: extrai o `.zip` e executa `INSTALAR.bat` (só copia a DLL e o ini para a pasta do jogo).
3. **Seu PC**: instale na cópia de trabalho (`powershell -ExecutionPolicy Bypass -File tools\install-mod.ps1`), deixando `mode=off` e `bind=0.0.0.0` no `lsw-online.ini`. **Nunca** instale na instalação original (`C:\Games\LEGO Star Wars`).
4. Se estiverem em redes diferentes, conectem ambos numa VPN de LAN (Tailscale, ZeroTier ou Radmin).
5. **No jogo**: o menu **LSW Online** abre no topo da tela (**F8** abre/fecha). Um escolhe `[1] Criar Sala` (o código já vai para a área de transferência) e o outro escolhe `[2] Entrar em Sala`, cola (`Ctrl+V`) e aperta `Enter`. Na primeira vez que o host criar sala, permita `LEGOStarWarsSaga.exe` no Firewall do Windows.

## 2. Roteiro de verificação

Marque o que funcionou e anote qualquer diferença entre as duas telas:

| # | O que testar | Esperado |
|---|---|---|
| 1 | Conexão inicial | Overlay do host mostra `conectado com <nome>`; cliente conecta sem precisar reiniciar |
| 2 | Seguir fase | Host entra em `Negotiations_a` (Ep. I Cap. 1); cliente carrega a mesma fase sozinho |
| 3 | Entrada automática do P2 | P2 aparece nos dois PCs após o carregamento; cada um tem um personagem diferente (cliente cede se forem iguais) |
| 4 | Movimento, pulo, ataque e Força | O boneco do outro anda, pula e usa sabre/Força sem teleporte constante (erro baixo no overlay) |
| 5 | Troca de personagem (K) | Troca para membro da IA espelha no outro PC; os dois apertando K perto trocam de corpo entre si |
| 6 | Dano e morte do jogador | Perder coração ou morrer desmonta e renasce nos dois PCs; boneco local não toma dano de inimigo local |
| 7 | Dano em inimigos | Golpes do P1 derrubam dróides nos dois PCs |
| 8 | Pausa (Esc) | Pausar num PC abre/fecha o menu de pausa no outro |
| 9 | Fase de veículo (`PodRace_A` ou `Dogfight_A`) | Os dois veículos se movem e viram pelo input remoto |
| 10 | Reconexão / troca de fase | Sair para o hub ou reconectar não trava o canal de eventos (`eventos X/Y (+Z)` sem `SEM ACK`) |

## 3. Se houver problema

- Anote em qual item e fase aconteceu e o que apareceu na tela de cada PC.
- Guarde o `lsw-online.log` **dos dois PCs** (fica na pasta do jogo ao lado de `LEGOStarWarsSaga.exe`).
- Ao terminar no PC de trabalho, devolva `C:\Games\LEGO Star Wars - work\lsw-online.ini` para `mode=off` e `connect=`.
