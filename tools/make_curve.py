"""assets/deadzone.svg + deadzone.pt-BR.svg: measured stock response vs CameraAlien's optional remap.
Measured points come from a CameraAlien diagnostic log (raw XInput radius vs camera input magnitude)."""
import os, re, sys, math, statistics
LOG = sys.argv[1]
S = re.compile(r'rawR=\(([-+.\d]+),([-+.\d]+)\).*?mag=([-+.\d]+) mouse=0')
bins = {}
for l in open(LOG, errors='replace'):
    m = S.search(l)
    if m:
        r = min(1.0, math.hypot(float(m.group(1)), float(m.group(2))))
        bins.setdefault(min(19, int(r / 0.05)), []).append(float(m.group(3)))
pts = [((b + 0.5) * 0.05, statistics.median(v), len(v)) for b, v in sorted(bins.items()) if len(v) >= 8]
n_total = sum(len(v) for v in bins.values())
T = {'en': dict(title='Right stick response', x='stick travel', y='camera speed', stock='game (measured)',
                mod='CameraAlien, CorrigirZonaMorta = 1', dead='dead: 31%', note=f'dots: median of {n_total} in-game readings'),
     'pt': dict(title='Resposta do analógico direito', x='curso do analógico', y='velocidade da câmera', stock='jogo (medido)',
                mod='CameraAlien, CorrigirZonaMorta = 1', dead='morto: 31%', note=f'pontos: mediana de {n_total} leituras no jogo')}
W, H, L, R, TOP, B = 1200, 520, 110, 60, 70, 80
pw, ph = W - L - R, H - TOP - B
X = lambda v: L + v * pw
Y = lambda v: TOP + (1 - v) * ph
def svg(t):
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" font-family="Segoe UI, Helvetica Neue, Helvetica, Arial, sans-serif">\n',
         '  <defs><linearGradient id="bg" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#0b120d"/><stop offset="1" stop-color="#101a13"/></linearGradient></defs>\n',
         f'  <rect width="{W}" height="{H}" rx="14" fill="url(#bg)"/>\n',
         f'  <text x="{L}" y="44" font-size="22" font-weight="700" fill="#e6efe8">{t["title"]}</text>\n']
    for i in range(0, 11):
        v = i / 10
        o.append(f'  <line x1="{X(v):.0f}" y1="{TOP}" x2="{X(v):.0f}" y2="{TOP + ph}" stroke="#1c2a20" stroke-width="1"/>\n')
        o.append(f'  <line x1="{L}" y1="{Y(v):.0f}" x2="{L + pw}" y2="{Y(v):.0f}" stroke="#1c2a20" stroke-width="1"/>\n')
        if i % 2 == 0:
            o.append(f'  <text x="{X(v):.0f}" y="{TOP + ph + 24}" text-anchor="middle" font-size="14" fill="#9fb3a5">{i * 10}%</text>\n')
            o.append(f'  <text x="{L - 12}" y="{Y(v) + 5:.0f}" text-anchor="end" font-size="14" fill="#9fb3a5">{i * 10}%</text>\n')
    o.append(f'  <text x="{L + pw / 2:.0f}" y="{H - 22}" text-anchor="middle" font-size="15" fill="#cfe0d4">{t["x"]}</text>\n')
    o.append(f'  <text x="34" y="{TOP + ph / 2:.0f}" text-anchor="middle" font-size="15" fill="#cfe0d4" transform="rotate(-90 34 {TOP + ph / 2:.0f})">{t["y"]}</text>\n')
    # dead band
    o.append(f'  <rect x="{X(0):.0f}" y="{TOP}" width="{X(0.31) - X(0):.0f}" height="{ph}" fill="#2a1a14" opacity="0.55"/>\n')
    o.append(f'  <text x="{(X(0) + X(0.31)) / 2:.0f}" y="{TOP + 26}" text-anchor="middle" font-size="15" font-weight="600" fill="#e0a080">{t["dead"]}</text>\n')
    # stock line
    o.append(f'  <polyline points="{X(0):.0f},{Y(0):.0f} {X(0.31):.0f},{Y(0):.0f} {X(1):.0f},{Y(1):.0f}" fill="none" stroke="#7d8f82" stroke-width="3" stroke-dasharray="8 6"/>\n')
    # mod line
    o.append(f'  <polyline points="{X(0):.0f},{Y(0):.0f} {X(0.08):.0f},{Y(0):.0f} {X(1):.0f},{Y(1):.0f}" fill="none" stroke="#8ee36b" stroke-width="3.5"/>\n')
    for x, y, n in pts:
        o.append(f'  <circle cx="{X(x):.0f}" cy="{Y(y):.0f}" r="6" fill="#e6efe8" stroke="#0b120d" stroke-width="2"/>\n')
    # legend
    lx, ly = int(L + pw * 0.58), int(TOP + ph * 0.70)
    o.append(f'  <rect x="{lx - 20}" y="{ly - 28}" width="420" height="112" rx="10" fill="#111814" stroke="#2f5c39"/>\n')
    o.append(f'  <line x1="{lx}" y1="{ly}" x2="{lx + 40}" y2="{ly}" stroke="#7d8f82" stroke-width="3" stroke-dasharray="8 6"/><circle cx="{lx + 20}" cy="{ly}" r="5" fill="#e6efe8"/>\n')
    o.append(f'  <text x="{lx + 54}" y="{ly + 5}" font-size="15" fill="#cfe0d4">{t["stock"]}</text>\n')
    o.append(f'  <line x1="{lx}" y1="{ly + 32}" x2="{lx + 40}" y2="{ly + 32}" stroke="#8ee36b" stroke-width="3.5"/>\n')
    o.append(f'  <text x="{lx + 54}" y="{ly + 37}" font-size="15" fill="#b9f59a">{t["mod"]}</text>\n')
    o.append(f'  <text x="{lx}" y="{ly + 68}" font-size="13" fill="#9fb3a5">{t["note"]}</text>\n')
    o.append('</svg>\n')
    return ''.join(o)
root = os.path.join(os.path.dirname(__file__), '..', 'assets')
open(os.path.join(root, 'deadzone.svg'), 'w', encoding='utf-8').write(svg(T['en']))
open(os.path.join(root, 'deadzone.pt-BR.svg'), 'w', encoding='utf-8').write(svg(T['pt']))
print('points', [(round(x, 3), round(y, 2), n) for x, y, n in pts])
