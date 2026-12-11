<p align="center">
  <img src="assets/banner.jpg" alt="Alien: Isolation Camera Mod: câmera melhor no controle e giro rápido" width="100%">
</p>

<h1 align="center">CameraAlien</h1>

<p align="center">
  <b>Uma câmera de controle melhor para Alien: Isolation.</b><br>
  A visão para quando você solta o analógico, e o giro de 180° leva 350 ms em vez de mais de um segundo.
</p>

<p align="center">
  <a href="https://github.com/sidnei-almeida/alien-isolation-cameraalien/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/sidnei-almeida/alien-isolation-cameraalien?color=2ea043&label=release"></a>
  <a href="https://github.com/sidnei-almeida/alien-isolation-cameraalien/actions/workflows/build.yml"><img alt="Build" src="https://github.com/sidnei-almeida/alien-isolation-cameraalien/actions/workflows/build.yml/badge.svg"></a>
  <a href="LICENSE"><img alt="Licença: MIT" src="https://img.shields.io/badge/license-MIT-blue.svg"></a>
  <img alt="Plataformas" src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20(Proton)-555">
  <img alt="Jogo" src="https://img.shields.io/badge/Alien%3A%20Isolation-Steam-171a21">
</p>

<p align="center"><a href="README.md">🇺🇸 Read in English</a></p>

---

Jogue Alien: Isolation no controle e duas coisas se entregam. Você mexe o analógico direito para olhar uma
esquina e **a visão continua deslizando depois que você solta**, então passa do ponto justo quando precisava parar.
E virar para fugir do Alien leva um segundo inteiro segurando o analógico, porque **a câmera não gira mais rápido
que uns 170° por segundo**.

<p align="center">
  <img src="assets/quick-turn.webp" alt="Giro rápido do CameraAlien no jogo: cinco giros de 180 graus, cada um em 350 ms" width="100%">
</p>
<p align="center"><sub>Gameplay real no controle: B + para trás, 180° em 350 ms, andando logo em seguida. Clareado para a web.</sub></p>

**O CameraAlien corrige a câmera em si.** Ele não simula comandos nem briga com o jogo: muda os dois pontos do
código da câmera onde esses limites ficam, e confere cada byte antes de mexer em qualquer coisa.

## Sumário

- [Destaques](#destaques)
- [Como funciona](#como-funciona)
- [O giro rápido](#o-giro-rápido)
- [A zona morta do analógico (opcional)](#a-zona-morta-do-analógico-opcional)
- [Requisitos](#requisitos)
- [Instalação](#instalação)
- [Primeira abertura](#primeira-abertura)
- [Configuração](#configuração)
- [Desinstalar](#desinstalar)
- [Problemas comuns](#problemas-comuns)
- [Compatibilidade](#compatibilidade)
- [Compilar o código](#compilar-o-código)
- [Créditos](#créditos)

## Destaques

- **Sem deslizar.** A visão para no instante em que você solta o analógico. Quer um pouco de peso de volta, para
  ficar mais cinematográfico? Um número no ini, de `0` (nenhum) a `1` (original).
- **Um giro rápido de verdade.** 180° em 350 ms, com início e fim suaves, no estilo do remake de Resident Evil 2.
  O limite de velocidade da câmera do jogo não vale aqui, então todo giro completa.
- **Saia andando na hora.** A Amanda fica parada enquanto gira, e o analógico esquerdo volta a valer bem no fim:
  empurre para a frente e ela já está andando quando o giro termina. Sem esperar nada "soltar".
- **Gire de novo na hora, nunca duas vezes sem querer.** O próximo giro vale 100 ms depois do fim do anterior, e só
  quando o empurrão do QuickTurn já parou, então o final dele não dispara um segundo giro.
- **Correção opcional da zona morta.** O jogo ignora os primeiros 31% do curso do analógico direito. O
  CameraAlien pode trocar isso por 8%, e a mira lenta e pequena finalmente responde. Vem desligada.
- **Ajustes ao vivo.** Edite o `CameraAlien.ini` com o jogo aberto: vale em menos de um segundo.
- **Seguro por design.** Cada ponto alterado é conferido byte a byte ao iniciar. Se algo não bater (outra versão,
  uma atualização), aquela parte fica original e o log explica o motivo. Nenhum arquivo do jogo é alterado.
- **Pequeno e aberto.** Um arquivo em C, licença MIT.

## Como funciona

<p align="center">
  <img src="assets/how-it-works.pt-BR.svg" alt="Como o CameraAlien funciona: analógico direito, entrada do jogo, ângulo alvo da câmera, o que você vê; caminho do giro do QuickTurn ao CameraAlien" width="100%">
</p>

A câmera do jogador guarda **dois ângulos**: o *alvo*, que o analógico move, e o *visível*, que aparece na tela.
A cada quadro, o ângulo visível anda uma parte do caminho até o alvo:

```
visível += d × |d|^(1 − movement_damping)        d = alvo − visível
```

O `movement_damping` vale **0,75** no jogo normal (até 0,87 em algumas situações). Como o passo diminui conforme a
distância fica pequena, os últimos graus demoram para fechar, e é isso que você sente depois de soltar.
O CameraAlien multiplica o expoente pela `Inercia`: em `0`, o passo é a distância inteira, e a visão fica
exatamente no alvo.

O giro é limitado em outro lugar: o analógico soma `movement_speed × analógico × tempo` ao alvo, e o
`movement_speed` é 1,0 (meia volta por segundo, uns 170°/s com a sensibilidade). Por isso, mesmo com o analógico no
máximo, virar para trás leva mais de um segundo. O giro rápido escreve o ângulo alvo direto, então esse limite não
vale para ele.

Quer os detalhes, ou construir em cima disso? O guia [Por dentro da câmera do jogador](docs/REVERSE-ENGINEERING.pt-BR.md)
lista cada endereço, campo e medição.

## O giro rápido

O comando em si (**B + analógico esquerdo para trás**, ou a tecla **G**) vem do mod [**QuickTurn**](https://www.nexusmods.com/alienisolation/mods/187), que também impede
o B de abrir a roda do inventário. Sozinho, o QuickTurn gira empurrando o analógico da câmera por você, então fica
preso ao mesmo limite de 170°/s: nos nossos testes, nenhum giro dele chegou a 180° antes do corte de segurança
(depois de uns 900 ms), e ele deixava o analógico esquerdo bloqueado por uns 650 ms.

Com o CameraAlien instalado:

| | QuickTurn sozinho | QuickTurn + CameraAlien |
|---|---|---|
| Completa 180° | não, corta antes de 180° | sempre |
| Tempo do giro | ~900 ms, e corta | 350 ms (ajustável) |
| Analógico esquerdo de volta | ~650 ms depois do início | ~270 ms, no fim do giro |
| Giro duplo sem querer | possível | evitado; próximo giro 100 ms depois do anterior |

Como as peças se encaixam: o CameraAlien percebe o momento em que o QuickTurn começa a empurrar (câmera recebendo
comando no máximo com o seu analógico direito parado), assume, gira o ângulo alvo 180° numa curva suave, segura a
Amanda parada e devolve o seu analógico esquerdo real ao jogo. O QuickTurn vê o ângulo alcançado e registra o giro
como completo.

> Sem o QuickTurn, todo o resto do CameraAlien funciona; só o giro rápido fica sem o que o dispare.
> Está nos planos uma versão que reconhece o comando sozinha.

## A zona morta do analógico (opcional)

<p align="center">
  <img src="assets/deadzone.pt-BR.svg" alt="Resposta do analógico direito: o jogo ignora os primeiros 31% do curso; o CameraAlien pode começar em 8%" width="100%">
</p>

Medimos dentro do jogo, comparando o valor real do controle com o que chega na câmera: a câmera fica em **zero até
o analógico estar a 31% do caminho**, em qualquer direção, e depois sobe em linha reta até 100%. Mira lenta e
pequena simplesmente não acontece.

Com `CorrigirZonaMorta = 1`, o CameraAlien refaz essa resposta para começar em 8% (`ZonaMorta`). O ajuste do jogo
que alinha empurrões quase retos é mantido, e comandos que outros mods injetam (como o empurrão do QuickTurn) passam
sem mudança. Vem desligado porque um analógico gasto pode andar sozinho com zona morta pequena; suba a `ZonaMorta`
se isso acontecer.

## Requisitos

- **Alien: Isolation, versão Steam.** Outras versões (Epic, GOG, Microsoft Store) têm código diferente; o
  CameraAlien percebe isso e fica desligado.
- **Windows**, ou **Linux com Steam + Proton**.
- **Um controle.** As correções de câmera funcionam com qualquer controle XInput, inclusive pelo Steam Input.
- Um **carregador ASI**: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader). Se você já usa
  mods como Alias Isolation, Mouse Fix ou VozAlien, provavelmente já tem; senão, os instaladores colocam.
- Para o giro rápido: o mod [**QuickTurn**](https://www.nexusmods.com/alienisolation/mods/187) (`AlienIsolationQuickTurn.asi`), no Nexus Mods.

## Instalação

### Linux (Steam / Proton)

```bash
curl -fsSL https://raw.githubusercontent.com/sidnei-almeida/alien-isolation-cameraalien/main/install.sh | bash
```

Depois, confira se as **Opções de inicialização** do jogo na Steam carregam o carregador ASI (o instalador mostra
a linha exata):

```
WINEDLLOVERRIDES="d3d11=n,b" %command%
```

Já tem um `WINEDLLOVERRIDES` (ReShade, ajustes de DXVK…)? Acrescente `d3d11=n,b` com um `;`, por exemplo
`WINEDLLOVERRIDES="d3d11=n,b;dxgi=n,b" %command%`.

### Windows (PowerShell)

```
irm https://raw.githubusercontent.com/sidnei-almeida/alien-isolation-cameraalien/main/install.ps1 | iex
```

### O que os instaladores fazem

1. Procuram o Alien: Isolation em todas as suas bibliotecas da Steam (ou use `--game-dir` / `-GameDir`).
2. Avisam se o `AI.exe` não for a versão Steam suportada.
3. Baixam `CameraAlien.asi` e `CameraAlien.ini` do lançamento mais recente.
4. Mantêm o carregador ASI que você já tiver, ou instalam o Ultimate ASI Loader **v10.0.1** (versão fixa,
   conferida por SHA-256) como `d3d11.dll` (ou `winmm.dll`, se o `d3d11.dll` já estiver em uso).
5. Copiam o mod para o lado do `AI.exe`. Um `CameraAlien.ini` que já exista nunca é sobrescrito.

### Instalação manual

1. Baixe `CameraAlien.asi` e `CameraAlien.ini` em [Releases](https://github.com/sidnei-almeida/alien-isolation-cameraalien/releases/latest).
2. Coloque os dois ao lado do `AI.exe`.
3. Confira se há um carregador ASI instalado (e, no Proton, liberado como mostrado acima).

## Primeira abertura

Abra o jogo e veja o `CameraAlien.log` ao lado do `AI.exe`. Um início sem problemas fica assim:

```
--- CameraAlien 1.0.0 ---
config: Ativo=1 Inercia=0.00 CorrigirZonaMorta=0 ZonaMorta=0.08 ZonaMortaDoJogo=0.31 Diagnostico=0
AI.exe base 7A040000
inertia hook installed @ 7A06E353
XInputGetState found
camera input hook installed @ 7A06D200
stick hook installed (game XInput poll)
quick turn: 180 deg in 350 ms (curve 0)
```

A última linha aparece a cada giro rápido.

## Configuração

Edite o `CameraAlien.ini` ao lado do `AI.exe`. **As mudanças valem com o jogo aberto.**

| Seção / chave | Padrão | O que faz |
|---|---|---|
| `[Geral] Ativo` | `1` | `0` volta tudo ao original na hora. |
| `[Camera] Inercia` | `0.0` | Deslize depois de soltar. `0` = nenhum, `1` = original, `0.3` a `0.5` mantém um pouco de peso. Vale também para o mouse. |
| `[GiroRapido] DuracaoMs` | `350` | Tempo do giro. `250` fica mais seco; `0` volta ao giro do próprio QuickTurn. |
| `[GiroRapido] Curva` | `0` | `0` acelera e freia suave; `1` sai rápido e freia no fim. |
| `[GiroRapido] LiberarAntesMs` | `80` | Quanto antes do fim do giro o analógico esquerdo volta a valer. |
| `[GiroRapido] TrasDepoisDeMs` | `150` | "Para trás" só vale se você continuar segurando por esse tempo depois do giro, para não dar um passinho de ré ao levar o analógico de trás para a frente. |
| `[GiroRapido] IntervaloMs` | `100` | Tempo mínimo entre dois giros, contado do fim do primeiro. |
| `[Analogico] CorrigirZonaMorta` | `0` | `1` troca a zona morta de 31% do analógico direito. |
| `[Analogico] ZonaMorta` | `0.08` | A sua zona morta com a correção ligada. Suba se a visão andar sozinha. |
| `[Analogico] Expoente` | `1.0` | Resposta do analógico direito: velocidade = curso ^ `Expoente`. `1.0` = linear; `1.5` gira mais devagar no começo do curso (35% da velocidade com metade do curso) para mirar fino, e o curso todo continua dando a velocidade máxima. |
| `[Cinematico] AceleracaoMs` | `0` | Câmera de tripé com cabeça fluida (desligada por padrão): tempo para a visão pegar a velocidade pedida. `150` para gravar. |
| `[Cinematico] FrenagemMs` | `0` | Tempo para frear quando você alivia ou solta. `300` para gravar; `0` = para junto com o analógico. |
| `[Cinematico] ParadaMaxGraus` | `3` | O máximo que a visão desliza depois de soltar, por mais rápido que você estivesse girando. `0` = sem limite. |
| `[Diagnostico] Ativo` | `0` | `1` registra o analógico real contra a entrada da câmera a cada quadro. Só para relatar problemas. |

## Desinstalar

```
# Linux
curl -fsSL https://raw.githubusercontent.com/sidnei-almeida/alien-isolation-cameraalien/main/install.sh | bash -s -- --uninstall
```

```
# Windows (PowerShell)
$script = irm https://raw.githubusercontent.com/sidnei-almeida/alien-isolation-cameraalien/main/install.ps1
& ([scriptblock]::Create($script)) -Uninstall
```

Ou simplesmente apague o `CameraAlien.asi` da pasta do jogo. O carregador ASI fica no lugar (outros mods podem
usá-lo).

## Problemas comuns

| Sintoma | Causa / solução |
|---|---|
| Nenhum `CameraAlien.log` | O carregador ASI não está carregando. No Proton, confira o `WINEDLLOVERRIDES` nas opções de inicialização. |
| `signature mismatch ... NOT patched` | Não é a versão Steam, ou o jogo foi atualizado. Aquela parte do mod fica desligada de propósito. |
| O giro rápido não faz nada | O [QuickTurn](https://www.nexusmods.com/alienisolation/mods/187) não está instalado, ou `DuracaoMs = 0`. Veja se o log do próprio QuickTurn registra o giro. |
| A visão anda sozinha | Só com `CorrigirZonaMorta = 1`: suba a `ZonaMorta` para `0.12` ou `0.15`. |
| Senti falta do peso antigo | Ponha `Inercia = 0.3` (ou até `1`) jogando e compare. |
| O antivírus acusa o `.asi` | Mods ASI são DLLs sem assinatura injetadas por um carregador; compile você mesmo a partir do código, se tiver dúvida. |

Ao relatar um problema, anexe o `CameraAlien.log` (e, se pedirmos, um log com `[Diagnostico] Ativo = 1`).

## Compatibilidade

Testado junto, tudo ao mesmo tempo: **Mouse Fix** (Sevastopol Patch), **QuickTurn**, **VozAlien**,
**Alias Isolation**, ReShade e os mods de textura Enhanced Graphics / Bay's Overhaul. O CameraAlien e o Mouse Fix
alteram instruções diferentes do mesmo código de câmera, e o CameraAlien fica na frente do QuickTurn nas chamadas
de XInput do jogo, então cada um continua funcionando.

## Compilar o código

```bash
# Arch: pacman -S mingw-w64-gcc    Debian/Ubuntu: apt install gcc-mingw-w64-i686
./build.sh            # -> dist/CameraAlien.asi + dist/CameraAlien.ini
./install.sh --local  # instala a sua compilação no jogo
```

No Windows, use um shell **MINGW32** do MSYS2 (`pacman -S mingw-w64-i686-gcc`) e rode `CC=gcc ./build.sh`.

## Créditos

- O autor do [**QuickTurn**](https://www.nexusmods.com/alienisolation/mods/187), pelo comando de giro e pelo tratamento do B, que o CameraAlien usa como base.
- **lukeman3000**: [Mouse Fix / Sevastopol Patch](https://github.com/lukeman3000/sevastopol-patch) (MIT), cujas
  anotações sobre o código da câmera foram o ponto de partida para achar o caminho do controle.
- **ThirteenAG**: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) (MIT), baixado pelos instaladores quando necessário.

## Aviso

O CameraAlien é uma modificação de fã, não oficial. Não tem ligação com a SEGA, a Creative Assembly ou a 20th
Century Studios, nem é endossado por elas. Alien: Isolation e as marcas relacionadas pertencem aos seus donos.
Nenhum arquivo do jogo é distribuído.

## Licença

[MIT](LICENSE) © 2026 Sidnei Alves de Almeida
