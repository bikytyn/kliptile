import glob,os,sys,numpy as np
from PIL import Image
ims=[]
for f in sorted(glob.glob(sys.argv[1]+'/*.raw')):
  a=np.fromfile(f,'<u2').reshape(320,480); r=(a>>11)*255//31; g=((a>>5)&63)*255//63; b=(a&31)*255//31
  im=Image.fromarray(np.dstack([r,g,b]).astype('u1')); im.save(sys.argv[2]+'/'+os.path.basename(f)[:-4]+'.png'); ims.append(im)
c=3; rows=-(-len(ims)//c); s=Image.new('RGB',(c*490+10,rows*330+10),(90,90,90))
for i,im in enumerate(ims): s.paste(im,(10+i%c*490,10+i//c*330))
s.save(sys.argv[2]+'/overview.png')
