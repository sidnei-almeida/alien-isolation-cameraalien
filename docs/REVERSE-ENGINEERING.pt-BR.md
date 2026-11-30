# Por dentro da câmera do jogador

*English: [Inside the player camera](REVERSE-ENGINEERING.md)*

Anotações para quem quer entender ou ampliar o CameraAlien. Tudo aqui vale para a **versão Steam** do `AI.exe`
(32 bits, SHA-256 `dde66521…5819a90`). Os endereços são endereços virtuais com a base do arquivo `0x400000`; no
Proton o jogo costuma ser realocado (por exemplo para `0x7A040000`), então o mod sempre usa
`base do módulo + (VA − 0x400000)`.

Marcas: **[C]** confirmado lendo o código de máquina ou medindo no jogo, **[L]** provável, **[G]** palpite.

## 1. Do controle até a câmera

| Etapa | Onde | O que acontece |
|---|---|---|
| Leitura | `0xA0EE30` (dispositivo de controle, vtable `0x13E7670`, posição 8) | Chama `XInputGetState` pelo thunk `0x1008A7C` (chamadas em `0xA0EE65` e `0xA0EE87`). Os analógicos ficam como `short / 32767`, limitados a ±1 (`0x9765F0`), em `+0x268` (LX), `+0x26C` (LY), `+0x270` (RX), `+0x274` (RY); gatilhos `/255` em `+0x278` e `+0x27C`. **Sem zona morta aqui.** [C] |
| Leitura de eixo | `0x976780` (posição 2) | Devolve esses campos pelo id de eixo `0x10..0x17`. [C] |
| Ações | `DATA/INPUT.XML` | `cam_horizontal_rot` = `rstick_x`, `cam_vertical_rot` = `rstick_y`; ids de ação 3 e 2 na tabela em `0x164F30C`. [C] |
| Entrada da câmera | estrutura passada ao comportamento de câmera (veja §2) | Já chega com zona morta e ajustes. O ponto onde isso acontece não foi achado; em vez disso, foi **medido** (§4). [C] para a medição |

## 2. O comportamento de câmera

A câmera do jogador é um comportamento de câmera do CATHODE (vtable `0x11C65F0`, sem RTTI). O distribuidor
`0x4290D0` (vtable `0x11C64F8`, posição 2) chama a posição 15 de cada comportamento com `(float dt, Input *in)`;
na câmera do jogador, é **`0x42D200`**. [C]

### Estrutura de entrada (`in`)

| Offset | Tipo | Significado |
|---|---|---|
| `+0x00` | float | Entrada vertical. Medido: `= −RY` depois da zona morta do jogo. [C] |
| `+0x04` | float | Entrada horizontal. Medido: `= RX` depois da zona morta do jogo. [C] |
| `+0x10` | float | Magnitude, `hypot(x, y)`. A rampa de aceleração começa acima de `0.1`. [C] |
| `+0x18`, `+0x1C` | float | Movimento do mouse, usado no lugar de `+0` / `+4` quando `+0x28` está ligado. [C] |
| `+0x20` | float | Multiplicador, `0.95` no jogo (sensibilidade). [L] |
| `+0x28` | byte | A entrada vem do mouse. [C] |
| `+0x29` | byte | "Tem entrada": ligado exatamente quando a magnitude é maior que zero (1.355 amostras, sem exceção). [C] |

### Objeto da câmera (`cam`, o `this` de `0x42D200`)

| Offset | Significado | Valor no jogo |
|---|---|---|
| `+0xB4` / `+0xB8` | limites horizontais | |
| `+0xBC` / `+0xC0` | limites verticais | |
| `+0xC4` / `+0xC8` | `movement_speed` horizontal / vertical (analógico) | `1.0` / `0.6`; `0.40` / `0.32` em alguns estados [C] |
| `+0xCC` / `+0xD0` | `mouse_speed_hori` / `mouse_speed_vert` | |
| `+0xD4` | `movement_damping` | `0.75`; `0.87` em alguns estados [C] |
| `+0xE0` / `+0xE4` / `+0xE8` | `acceleration_duration` / `ease_in` / `ease_out` | `0.10` / `0.05` / `0.05` s [C] |
| `+0x1FC` / `+0x200` | ângulo **visível** horizontal / vertical | |
| `+0x204` / `+0x208` | ângulo **alvo** horizontal / vertical | |
| `+0x244` | tempo segurando o analógico (rampa de aceleração) | |

Os ângulos estão em unidades de π: o horizontal dá a volta em ±1 (uma volta inteira vale 2,0). Os nomes dos
parâmetros vêm das funções de leitura de parâmetros do CATHODE em `0x8DFDA0..0x8E01F0` (padrões: velocidade 0,7,
damping 0,7 limitado a 0..1). [C]

### O giro: `0x42D200`

`alvo_h += velocidade_h × y × |cos θ| × aceleração × in[+0x20] × dt` (e o mesmo no vertical com `velocidade_v`, `x`
e o fator de proporção 1,7778). Com `velocidade_h = 1,0` e o multiplicador 0,95, dá **0,95 × 180° ≈ 171° por
segundo** com o analógico no máximo, depois de uma rampa de 0,1 s. [C]

### O deslize: `0x42E040`

Uma vez por quadro, no horizontal e no vertical:

```
d        = ajusta_volta(alvo − visível)
visível += d × powf(|d|, 1 − movement_damping)        // 0x42E340..0x42E3C3, powf = 0xA6E08A
```

Com damping 0,75, o expoente é 0,25: uma diferença de 0,005 (cerca de 1°) fecha `0,005^0,25 ≈ 27%` por quadro,
então o final leva vários quadros. Quando as duas diferenças ficam abaixo de 0,001, o alvo é puxado para o ângulo
visível (é a escrita que o Mouse Fix remove em `0x42E3ED`). [C]

## 3. O que o CameraAlien altera

| Ponto | Bytes conferidos | Mudança |
|---|---|---|
| `0x42E353` (16 bytes) | `F3 0F 10 0D ?? ?? ?? ?? F3 0F 5C 8E D4 00 00 00 F3 0F 11 4C 24 1C E8`, e a constante precisa valer 1,0 | Pula para um trecho que calcula `xmm1 = (1 − damping) × Inercia`. Com `Inercia = 0`, o passo é a diferença inteira. |
| `0x42D200` (5 bytes) | `83 EC 14 53 56 8B F1 32 DB 38 9E 64 02 00 00` | Chama o mod com `(dt, in, cam)` antes do código original: correção da zona morta e giro rápido. |
| `0xA0EE65`, `0xA0EE87` (call rel32) | `E8` + destino `0x1008A7C`, thunk `FF 25` | As chamadas de XInput do jogo passam primeiro pelo mod e depois pelo que o thunk chamar (o QuickTurn se instala ali). |

Se alguma conferência falhar, aquela parte é pulada e o log avisa.

## 4. Medições

- **Zona morta.** 1.462 quadros registrados com o analógico direito real do XInput ao lado de `in[+0x10]`: zero até
  um raio de 0,31 em qualquer direção, depois linear até 1,0, ou seja `magnitude = (r − 0,31) / 0,69`, mais um
  pequeno ajuste que zera o eixo secundário perto dos eixos. [C]
- **QuickTurn.** O empurrão dele aparece como `|in[+0x04]| = 1,0` com o analógico direito real parado (ele altera
  só a importação do jogo; `GetProcAddress("XInputGetState")` continua devolvendo os valores reais). Sozinho,
  todo giro dele terminou no corte de segurança depois de ~900 ms; ele mantém o analógico esquerdo zerado até
  ~650 ms depois do início. [C]
- **Giro do CameraAlien.** Mais de 40 giros registrados em 350 ms (um em 366 ms, por um quadro atrasado), todos
  registrados como completos pelo QuickTurn. [C]

## 5. Perguntas em aberto

- Onde a zona morta do analógico é aplicada, entre o dispositivo e a entrada da câmera.
- Se o ângulo do corpo da Amanda tem suavização própria (nos testes, ele acompanha a câmera sem problema).
- Um comando de giro próprio (B + para trás) com o atraso do inventário, para dispensar o QuickTurn.
