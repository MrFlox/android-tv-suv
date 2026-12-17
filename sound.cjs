// Offline asset preparation. Input: mono signed 16-bit PCM, 24 kHz in .tools.
const fs=require("fs"), rate=24000;
function save(name,samples,rms){
  let peak=0,sum=0;
  for(let f of samples){peak=Math.max(peak,Math.abs(f));sum+=f*f}
  const gain=Math.min(.86/peak,rms/Math.sqrt(sum/samples.length));
  const result=Int16Array.from(samples,f=>Math.round(f*32767*gain));
  fs.writeFileSync("assets/"+name+".pcm",Buffer.from(result.buffer));
}
function recording(source,name,level,loop=false){
  const b=fs.readFileSync(".tools/"+source+".raw");
  const x=Float64Array.from(new Int16Array(b.buffer,b.byteOffset,b.length/2));
  if(loop){
    const len=2*rate;
    for(let i=0;i<len;i++){
      const a=i/len*Math.PI/2;
      x[i]=x[i]*Math.sin(a)+x[x.length-len+i]*Math.cos(a);
    }
    save(name,x.slice(0,-len),level);
  }else{
    for(let i=0;i<x.length;i++)x[i]*=Math.min(1,i/240,(x.length-i)/480);
    save(name,x,level);
  }
}
recording("Forest_Ambience","forest",.065,true);
recording("park_ambience_wind","wind",.049,true);
recording("park_ambience_river","river",.055,true);
recording("ribbit_01","frog",.078);
recording("ribbit_02","frog2",.078);
recording("cricket","cricket",.034);

// Original fingerpicked miniature. Each string rings independently.
let seed=7123;
function rand(){seed=seed*16807%2147483647;return seed/2147483647}
const out=new Float64Array(24*rate);
function pick(t,note,velocity){
  const f=440*2**((note-69)/12),offset=Math.floor(rate*(t+.014*rand()));
  const pluck=.18+rand()*.07;
  for(let k=1;k<=16;k++){
    const freq=f*k*Math.sqrt(1+.000018*k*k);
    const body=1+.8*Math.exp(-(((freq-190)/45)**2))+.42*Math.exp(-(((freq-105)/20)**2));
    let amp=body*velocity*Math.sin(Math.PI*k*pluck)/k**1.48;
    const decay=Math.exp(-(1.24+.32*k+.0005*f)/rate);
    const step=2*Math.PI*freq/rate;
    for(let j=0;j<rate*4 && offset+j<out.length;j++){
      out[offset+j]+=amp*Math.sin(j*step)*Math.min(1,j/72);
      amp*=decay;
    }
  }
  for(let j=0;j<900;j++)out[offset+j]+=(rand()-.5)*velocity*.034*Math.exp(-j/170);
}
const bars=[
[38,45,54,64,62,57],[35,47,54,59,62,66],[31,43,50,59,57,54],[33,45,52,57,59,0],
[38,45,54,66,69,64],[35,42,50,62,59,57],[31,43,50,54,57,64],[38,45,54,62,0,0]];
for(const [i,[bass,fifth,third,a,b,c]] of bars.entries()){
  const notes=[bass,fifth,a,third,b,fifth,c,third];
  notes.forEach((n,j)=>{if(n && !(i===7&&j>3))pick(.15+i*2.52+j*.315,n,[.78,.44,.95,.49,.79,.38,.72,.36][j])});
}
for(const [lag,gain] of [[.039,.14],[.092,.13],[.193,.17],[.328,.12]]){
  const delay=Math.round(lag*rate);
  for(let i=delay;i<out.length;i++)out[i]+=out[i-delay]*gain;
}
save("guitar",out,.077);

recording("rain","rain",.086,true);
recording("fire","fire",.081,true);
recording("thunder","thunder",.124);
const feet=fs.readFileSync(".tools/fallfantozi.raw");
for(const [i,t] of [0,.435,.735,1.08].entries()){
  const x=Float64Array.from(new Int16Array(feet.buffer,feet.byteOffset+Math.round(t*rate)*2,6240));
  for(let j=0;j<x.length;j++)x[j]*=Math.min(1,j/60,(x.length-j)/1400);
  save("foot"+i,x,.076);
}

// Two dry wood taps followed by a soft rising chime.
const pickup=new Float64Array(rate*.55);
for(const [start,hz,decay,gain] of [[0,360,39,.8],[.046,485,42,.53],[.065,880,11,.34],[.14,1320,10,.23]]){
  for(let i=Math.round(rate*start);i<pickup.length;i++){
    const t=i/rate-start, phase=2*Math.PI*hz*t;
    const knock=decay>30 ? .45*Math.sin(2.36*phase)+(rand()-.5)*Math.exp(-95*t):0;
    pickup[i]+=gain*(Math.sin(phase)+knock)*Math.exp(-decay*t)*Math.min(1,t*800);
  }
}
save("pickup",pickup,.087);
