"""Generates assets/how-it-works.svg and assets/how-it-works.pt-BR.svg (same style as VozAlien's diagram)."""
import os

T = {
    'en': dict(
        stick='Right stick', stick_s='your thumb',
        inp='Game stick input', inp_s='first 31% of travel ignored',
        tgt='Camera target angle', tgt_s='where the view should point',
        qt='QuickTurn mod', qt_s='B + left stick back',
        turn='CameraAlien turn', turn_s='180° in 350 ms, eased',
        vis='What you see', vis_s='visible angle chases the target',
        dz='CameraAlien: 8% deadzone (optional)',
        inert='CameraAlien: stops with the stick',
        walk='Amanda still while turning, walks right after',
        a_push='turn starts', a_frame='every frame', a_write='writes the angle',
    ),
    'pt': dict(
        stick='Analógico direito', stick_s='o seu polegar',
        inp='Entrada do jogo', inp_s='ignora os primeiros 31% do curso',
        tgt='Ângulo alvo da câmera', tgt_s='para onde a visão deve apontar',
        qt='Mod QuickTurn', qt_s='B + analógico esquerdo para trás',
        turn='Giro do CameraAlien', turn_s='180° em 350 ms, suave',
        vis='O que você vê', vis_s='o ângulo visível segue o alvo',
        dz='CameraAlien: zona morta de 8% (opcional)',
        inert='CameraAlien: para junto com o analógico',
        walk='Amanda parada no giro, anda logo depois',
        a_push='o giro começa', a_frame='a cada quadro', a_write='escreve o ângulo',
    ),
}

W, H = 1200, 600
C1, C2, C3 = (30, 250), (420, 300), (860, 310)


def box(x, w, y, title, sub, hi=False):
    cx = x + w / 2
    fill, stroke, sw, tcol, tw = ('#15241a', '#8ee36b', 2.5, '#b9f59a', 700) if hi else ('#131c16', '#2f5c39', 2, '#e6efe8', 600)
    return (f'  <g>\n    <rect x="{x}" y="{y}" width="{w}" height="96" rx="10" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"/>\n'
            f'    <text x="{cx:.0f}" y="{y + 42}" text-anchor="middle" font-size="22" font-weight="{tw}" fill="{tcol}">{title}</text>\n'
            f'    <text x="{cx:.0f}" y="{y + 70}" text-anchor="middle" font-size="15" fill="#9fb3a5">{sub}</text>\n  </g>\n')


def pill(cx, y, text, w):
    return (f'  <rect x="{cx - w / 2:.0f}" y="{y}" width="{w}" height="40" rx="20" fill="#15241a" stroke="#8ee36b" stroke-width="1.5"/>\n'
            f'  <text x="{cx:.0f}" y="{y + 26}" text-anchor="middle" font-size="15" font-weight="600" fill="#b9f59a">{text}</text>\n')


def label(x, y, text, size=13, col='#9fb3a5'):
    return f'  <text x="{x:.0f}" y="{y:.0f}" text-anchor="middle" font-size="{size}" fill="{col}">{text}</text>\n'


def svg(t):
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
         'font-family="Segoe UI, Helvetica Neue, Helvetica, Arial, sans-serif">\n',
         '  <defs>\n'
         '    <marker id="arrow" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="9" markerHeight="9" orient="auto-start-reverse">\n'
         '      <path d="M0,0 L10,5 L0,10 z" fill="#8ee36b"/>\n    </marker>\n'
         '    <marker id="arrow-dim" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="8" markerHeight="8" orient="auto-start-reverse">\n'
         '      <path d="M0,0 L10,5 L0,10 z" fill="#5f7d66"/>\n    </marker>\n'
         '    <linearGradient id="bg" x1="0" y1="0" x2="1" y2="1">\n'
         '      <stop offset="0" stop-color="#0b120d"/>\n      <stop offset="1" stop-color="#101a13"/>\n    </linearGradient>\n'
         '  </defs>\n\n', f'  <rect width="{W}" height="{H}" rx="14" fill="url(#bg)"/>\n\n']
    y1, y2, y3 = 40, 270, 470
    # row 1: stick -> game input -> target angle
    o.append(box(*C1, y1, t['stick'], t['stick_s']))
    o.append(box(*C2, y1, t['inp'], t['inp_s']))
    o.append(box(*C3, y1, t['tgt'], t['tgt_s']))
    o.append(f'  <line x1="{C1[0] + C1[1]}" y1="{y1 + 48}" x2="{C2[0] - 6}" y2="{y1 + 48}" stroke="#5f7d66" stroke-width="2" marker-end="url(#arrow-dim)"/>\n')
    o.append(f'  <line x1="{C2[0] + C2[1]}" y1="{y1 + 48}" x2="{C3[0] - 6}" y2="{y1 + 48}" stroke="#8ee36b" stroke-width="2.5" marker-end="url(#arrow)"/>\n')
    # deadzone pill under the input -> target arrow
    mid = (C2[0] + C2[1] + C3[0]) / 2
    o.append(f'  <line x1="{mid:.0f}" y1="{y1 + 52}" x2="{mid:.0f}" y2="{y1 + 150}" stroke="#5f7d66" stroke-width="1.5" stroke-dasharray="5 5"/>\n')
    o.append(pill(mid - 150, y1 + 150, t['dz'], 380))
    # row 2: QuickTurn -> CameraAlien turn -> target (diagonal)
    o.append(box(*C1, y2, t['qt'], t['qt_s']))
    o.append(box(*C2, y2, t['turn'], t['turn_s'], hi=True))
    o.append(f'  <line x1="{C1[0] + C1[1]}" y1="{y2 + 48}" x2="{C2[0] - 6}" y2="{y2 + 48}" stroke="#8ee36b" stroke-width="2.5" marker-end="url(#arrow)"/>\n')
    o.append(label((C1[0] + C1[1] + C2[0]) / 2, y2 + 36, t['a_push']))
    gx, gy = C2[0] + C2[1], y2 + 20
    cx, cy = C3[0] + 60, y1 + 96
    o.append(f'  <path d="M{gx},{gy} C{gx + 80},{gy - 10} {cx - 40},{cy + 90} {cx},{cy + 8}" fill="none" stroke="#8ee36b" stroke-width="2.5" marker-end="url(#arrow)"/>\n')
    o.append(f'  <text x="{gx + 190}" y="{gy - 18}" text-anchor="start" font-size="13" fill="#cfe0d4">{t["a_write"]}</text>\n')
    o.append(pill(C2[0] + C2[1] / 2, y2 + 116, t['walk'], 380))
    # row 3: target -> what you see
    o.append(box(*C3, y3, t['vis'], t['vis_s']))
    vx = C3[0] + C3[1] / 2 + 40
    o.append(f'  <line x1="{vx:.0f}" y1="{y1 + 96}" x2="{vx:.0f}" y2="{y3 - 6}" stroke="#8ee36b" stroke-width="2.5" marker-end="url(#arrow)"/>\n')
    o.append(label(vx + 62, y2 + 52, t['a_frame'], 14, '#cfe0d4'))
    o.append(f'  <line x1="{C3[0] - 6}" y1="{y3 + 48}" x2="{C3[0] - 60}" y2="{y3 + 48}" stroke="#5f7d66" stroke-width="1.5" stroke-dasharray="5 5"/>\n')
    o.append(pill(C3[0] - 240, y3 + 28, t['inert'], 360))
    o.append('</svg>\n')
    return ''.join(o)


root = os.path.join(os.path.dirname(__file__), '..', 'assets')
open(os.path.join(root, 'how-it-works.svg'), 'w', encoding='utf-8').write(svg(T['en']))
open(os.path.join(root, 'how-it-works.pt-BR.svg'), 'w', encoding='utf-8').write(svg(T['pt']))
print('ok')
