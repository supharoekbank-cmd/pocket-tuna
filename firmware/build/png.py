import numpy as np, sys
from PIL import Image
ims=[]
for n in sys.argv[2:]:
  a=np.fromfile(n,dtype='<u2').reshape(448,368)
  r=((a>>11)&31)*255//31; g=((a>>5)&63)*255//63; b=(a&31)*255//31
  ims.append(Image.fromarray(np.dstack([r,g,b]).astype('uint8')))
W=Image.new('RGB',(378*len(ims),448),'white')
for i,im in enumerate(ims): W.paste(im,(i*378,0))
W.save(sys.argv[1])
