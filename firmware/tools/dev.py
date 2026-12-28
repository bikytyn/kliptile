"""Serial helper for development. PORT=COM14 python tools/dev.py stat "tap 26 125" "shot name" "wait 2" reset
Needs pyserial, pillow and numpy. Screenshots go to ../shots/. Remember that "tap" is a real touch and controls the printer."""
import serial,sys,time,struct,os
from serial.tools import list_ports
sys.stdout.reconfigure(encoding='utf8')
port=os.environ.get('PORT') or (lambda p: p[0].device if len(p)==1 else sys.exit('Set PORT, found: '+', '.join(x.device for x in p)))([x for x in list_ports.comports() if x.vid])
s=serial.Serial(); s.port=port; s.baudrate=int(os.environ.get("BAUD",460800)); s.timeout=.2; s.dtr=False; s.rts=False; s.open()
def rd(t):
  e=time.time()+t; b=b''
  while time.time()<e: b+=s.read(4096)
  if b: print(b.decode('utf8','replace').strip())
def shot(n):
  s.reset_input_buffer(); s.write(b'shot\n'); s.timeout=3; fb=bytearray(480*320*2); b=b''
  def need(k):
    nonlocal b
    while len(b)<k:
      d=s.read(max(1,min(16384,k-len(b))))
      if not d: raise SystemExit('shot: timeout')
      b+=d
    r,b=b[:k],b[k:]; return r
  h=need(4)
  while h not in(b'AREA',b'DONE'): h=h[1:]+need(1)
  while h==b'AREA':
    x,y,w,hh=struct.unpack('<4H',need(8)); d=need(w*hh*2)
    for r in range(hh): o=((y+r)*480+x)*2; fb[o:o+w*2]=d[r*w*2:(r+1)*w*2]
    h=need(4)
  s.timeout=.2; os.makedirs('../shots',exist_ok=True)
  from PIL import Image; import numpy as np
  a=np.frombuffer(bytes(fb),'<u2').reshape(320,480); Image.fromarray(np.dstack([(a>>11)*255//31,((a>>5)&63)*255//63,(a&31)*255//31]).astype('u1')).save(f'../shots/{n}.png'); print('saved',n)
for c in sys.argv[1:]:
  if c=='reset': s.rts=True; time.sleep(.1); s.rts=False
  elif c=='boot': s.dtr=True; time.sleep(.3); s.dtr=False; rd(1.5)   # stisk tlacitka BOOT
  elif c.startswith('wait '): rd(float(c[5:]))
  elif c.startswith('shot '): shot(c[5:])
  else: s.write((c+'\n').encode()); rd(.4)
