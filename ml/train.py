import json, numpy as np
r = np.random.default_rng(1)
# synthetic current ranges (A): normal, stall, no load
X = np.vstack([np.c_[r.normal(1,.02,600), r.uniform(a,b,600)] for a,b in [(.10,.30),(.36,.60),(0,.06)]])
y = np.repeat([0,1,2],600)
W1,b1,W2,b2 = r.normal(0,1,(2,8)), np.zeros(8), r.normal(0,1,(8,3)), np.zeros(3)
S = np.array([1,4])
for _ in range(4000):
    h = np.tanh(X*S@W1+b1); o = np.exp(h@W2+b2); o /= o.sum(1,keepdims=True)
    d = (o-np.eye(3)[y])/len(y); dh = d@W2.T*(1-h*h)
    W2 -= h.T@d; b2 -= d.sum(0); W1 -= (X*S).T@dh; b1 -= dh.sum(0)
print("training accuracy:", (o.argmax(1)==y).mean())
json.dump({k:v.tolist() for k,v in dict(W1=W1,b1=b1,W2=W2,b2=b2).items()}, open("ml/model.json","w"))
c = lambda a: "{"+",".join(c(x) if np.ndim(x) else f"{x:.5f}f" for x in a)+"}"
open("firmware/include/model.h","w").write(f"""#pragma once
#include <math.h>
const float W1[2][8]={c(W1)},BIAS1[8]={c(b1)},W2[8][3]={c(W2)},BIAS2[3]={c(b2)};
inline int classify(float v,float i){{
  float h[8],o[3]={{BIAS2[0],BIAS2[1],BIAS2[2]}};
  for(int j=0;j<8;j++){{h[j]=tanhf(v/12*W1[0][j]+i*4*W1[1][j]+BIAS1[j]);for(int k=0;k<3;k++)o[k]+=h[j]*W2[j][k];}}
  int m=o[1]>o[0];return o[2]>o[m]?2:m;
}}
""")
