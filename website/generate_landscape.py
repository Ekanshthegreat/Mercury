"""Render the homepage point-field illustration. No external assets are used."""
import math,random
from pathlib import Path
W,H=1600,1000

def render(destination,kind):
 rng=random.Random(71 if kind=='ridge' else 309)
 pieces=[f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}"><defs><linearGradient id="sky" x2="0" y2="1"><stop stop-color="{ "#bac2bc" if kind=="ridge" else "#a6acb8"}"/><stop offset=".6" stop-color="{ "#687b72" if kind=="ridge" else "#5c6478"}"/><stop offset="1" stop-color="#182023"/></linearGradient><radialGradient id="haze"><stop stop-color="#e3e6da" stop-opacity=".25"/><stop offset="1" stop-color="#e3e6da" stop-opacity="0"/></radialGradient></defs><path fill="url(#sky)" d="M0 0H1600V1000H0Z"/><ellipse cx="600" cy="160" rx="1000" ry="500" fill="url(#haze)"/>']
 # Several irregular silhouettes provide depth behind the point field.
 for layer in range(4):
  vertices=[]
  for i in range(161):
   u=i/160
   if kind=='ridge':
    peak=.9*math.exp(-((u-.57)/.20)**2)+.45*math.exp(-((u-.16)/.15)**2)
    jitter=.025*math.sin(u*89+layer)+.017*math.sin(u*207+layer*2)
    y=H*(.60+layer*.08-(peak+jitter)*(.28-layer*.025))
   else:
    y=H*(.48+layer*.1+.12*math.sin(u*5+layer*.6)+.05*math.sin(u*13+layer))
   vertices.append(f'{i*10:.1f},{y:.1f}')
  colors=['#7a8583','#596b65','#3c514a','#243b33'] if kind=='ridge' else ['#7b7f90','#626579','#484b62','#30364a']
  pieces.append(f'<path d="M0,1000 L'+ ' L'.join(vertices)+f' L1600,1000Z" fill="{colors[layer]}"/>')
 for row in range(190):
  v=row/189
  for col in range(280):
   u=col/279
   x=(u-.5)*(900+v*1200)+800+rng.uniform(-1,1)
   if kind=='ridge':
    ridge=(.72*math.exp(-((u-.52)/.24)**2)+.34*math.exp(-((u-.12)/.16)**2))
    waves=.045*math.sin(u*33+v*17)+.025*math.sin(u*79-v*23)+.017*math.cos(v*57+u*57)
    y=H*(.48+.72*v-(ridge+waves)*(.38-.16*v))
   else:
    waves=.13*math.sin(u*8+v*7)+.045*math.sin(u*23-v*13)+.017*math.sin(u*93+v*33)
    y=H*(.43+.73*v+waves*(1-.25*v))
   y+=rng.uniform(-.7,.7)
   radius=.50+v*1.35+rng.random()*.45
   if x<0 or x>W or y<0 or y>H:continue
   opacity=.24+v*.44+rng.random()*.25
   pieces.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{radius:.2f}" fill="#0a1513" opacity="{opacity:.2f}"/>')
 pieces.append('<path d="M0 0H1600V1000H0Z" fill="#0b1018" opacity=".16"/></svg>')
 Path(destination).write_text(''.join(pieces))
 print(destination,Path(destination).stat().st_size)
if __name__ == '__main__':
 root=Path(__file__).resolve().parents[1]
 node=(root/'src/simulation').is_dir()
 render(root/('public/landscape.svg' if node else 'website/landscape.svg'),'ridge' if node else 'wave')
