class Engine{
 // Kaskade P8 v4 – Moog-Kern (Ladder, Multidrive, Feedback, 2 Mod-Busse) + Prophet-Erweiterungen
 // (Poly Mod, 2-Pol-Hochpass, Osc-2 Low-Freq/Key-Track, Stereo-Spread, Distortion, Dual-FX, Arpeggiator)
 // + Multi-Modus: bis zu 6 Stimmen mit je eigenem Klangprogramm (Layer), Noten reihum verteilt.
 static get P2(){if(!Engine._p2){Engine._p2=new Float64Array(130);for(let i=0;i<130;i++)Engine._p2[i]=Math.pow(2,i-64)}return Engine._p2}
 static get GK(){return['mode','os','bendr','udet','vol','dist','spread','fxa','fxam','fxar','fxad','fxb','fxbm','fxbt','fxbf','arp','arpl','arpm','arpo','arpr','tempo','mvoices']}
 static get LK(){return['l1wave','l1rate','l1pitch','l1filt','l1pwm','l2wave','l2rate','l2pitch','l2filt','l2pwm','gon','glide','o1oct','o1wave','o2oct','o2freq','o2wave','sync','m1','msub','m2','mnoise','mfb','cut','res','drive','slope','kbd','feg','fa','fd','fs','fr','aa','ad','as','ar','analog','vel','pmfe','pmo2','pmfreq','pmshape','pmlpf','pmhpf','hcut','hres','henv','hkbd','o2lo','o2kt','plev','lcut','lhcut']}
 static get LSK(){return['lcut','res','drive','m1','msub','m2','mnoise','mfb','o1wave','o2wave','o2freq','feg','kbd','lhcut','hres','henv','pmfe','pmo2','plev']}
 static get GSK(){return['vol','dist','spread','fxam','fxad','fxbm','fxbf','fxbt','fxar']}
 constructor(sr,init,layers){
  this.sr=sr;this.os=0;this.sa=1-Math.exp(-1/(0.012*sr));
  this.isG={};for(const k of Engine.GK)this.isG[k]=1;
  this.lix={};Engine.LSK.forEach((k,i)=>this.lix[k]=i);this.gix={};Engine.GSK.forEach((k,i)=>this.gix[k]=i);
  this.g={};for(const k of Engine.GK)this.g[k]=0;this.g.mvoices=6;
  this.gs=new Float64Array(Engine.GSK.length);this.gt=new Float64Array(Engine.GSK.length);
  this.Ls=[];for(let l=0;l<6;l++){const p={};for(const k of Engine.LK)p[k]=0;p.lcut=10;p.lhcut=4.3;
   this.Ls.push({p,sv:new Float64Array(Engine.LSK.length),tg:new Float64Array(Engine.LSK.length),L1:{ph:0,sh:0,o:0},L2:{ph:.25,sh:0,o:0},cfa:0,cfd:0,cfr:0,caa:0,cad:0,car:0,gc:1,lP:0,lF:0,lW:0})}
  this.V=[];for(let i=0;i<8;i++)this.V.push(this.nv(i));
  this.bend=0;this.mw=0;this.sus=false;this.stack=[];this.age=0;this.last=60;this.rr=0;
  this.dx=[0,0];this.dy=[0,0];this.dp=1/(0.35*sr);this.dk=1/(0.5*sr);this.w1=[0,1,0,.5];this.w2=[0,1,0,.5];this.wv=[0,1,0,.5];
  this.hostTempo=0;this.held=[];this.arpNotes=[];this.arpPos=0;this.arpCnt=0;this.arpOn=-1;this.arpVel=.8;this.arpIdx=-1;this.arpDir=1;this.latchHeld=false;
  this.initFx();this.inited=false;
  this.setAll(init,layers);if(!this.os)this.setOS(4);this.inited=true;
 }
 nv(i){const r=Math.random,g=()=>(r()+r()+r()-1.5)/1.5;
  return{i,layer:0,note:60,vel:1,gate:false,act:false,held:false,age:0,pitch:60,tgt:60,uo:0,p1:r(),p2:r(),sq:1,sd:0,o1d:0,o2d:0,
   fe:0,fst:0,ae:0,ast:0,s0:0,s1:0,s2:0,s3:0,h1:0,h2:0,fb:0,da:0,db:0,dc:0,ta:0,tb:0,tc:0,ja:0,jb:0,nl:0,e1:0,e2:0,e3:0,
   c1:g()*.02,c2:g()*.02,tcf:g()*.05,te:1+g()*.05,tr:1+g()*.03,bias:.015+r()*.025,spc:-1,pl:1,pr:1,pos:[-1,1,-.55,.55,-.25,.25,-.8,.8][i]}}
 // o: alle Parameter (gelten für alle Layer); layers: optional 6 Objekte mit eigenen Layer-Werten
 setAll(o,layers){for(const k in o)this.set(k,o[k],-1);if(layers)layers.forEach((lo,l)=>{if(lo)for(const k in lo)if(!this.isG[k])this.set(k,lo[k],l)});
  this.gs.set(this.gt);for(const L of this.Ls)L.sv.set(L.tg)}
 setLayer(l,o){for(const k in o)if(!this.isG[k])this.set(k,o[k],l)}
 set(k,v,l){
  if(this.isG[k]){const g=this.g,pm=g.mode,pa=g.arp;g[k]=v;if(k in this.gix)this.gt[this.gix[k]]=v;
   if(k==='os'){this.setOS(v);return}
   if(k==='mode'&&this.inited&&pm!==v)this.panic();
   if(k==='arp'&&this.inited&&pa!==v){this.arpStop();this.releaseAll()}
   if(k==='arpl'&&!v&&this.held.length===0&&g.arp)this.arpStop();
   return}
  const sr=this.sr,c=(t,f)=>1-Math.exp(-f/(Math.max(t||0,1e-4)*sr));
  for(let i=(l>=0?l:0);i<(l>=0?l+1:6);i++){const L=this.Ls[i],p=L.p;p[k]=v;
   if(k==='cut')p.lcut=Math.log2(Math.max(v,1));if(k==='hcut')p.lhcut=Math.log2(Math.max(v,1));
   const q=k==='cut'?'lcut':k==='hcut'?'lhcut':k;if(q in this.lix)L.tg[this.lix[q]]=p[q];
   L.cfa=c(p.fa,1.4663);L.cfd=c(p.fd,3.5);L.cfr=c(p.fr,3.5);L.caa=c(p.aa,1.4663);L.cad=c(p.ad,3.5);L.car=c(p.ar,3.5);L.gc=p.gon?c(p.glide,3):1}
 }
 activeMask(){let m=0;for(let i=0;i<6;i++)if(this.V[i].act&&this.V[i].ae>.002)m|=1<<i;return m}
 setOS(n){
  n=n|0;if(n<1||n===this.os)return;this.os=n;const fo=this.sr,fO=fo*n;this.fO=fO;
  this.cmax=Math.min(0.42*fO,40000);this.ea=1-Math.exp(-2*Math.PI*Math.min(38000,0.4*fO)/fO);
  this.tl=new Float64Array(n);this.tr=new Float64Array(n);
  if(n===1)this.h=new Float64Array([1]);
  else{
   const fp=Math.min(20000,0.42*fo),fs=fo-fp,df=(fs-fp)/fO,L=Math.ceil(82/(2.285*2*Math.PI*df))|1,M=(L-1)/2,fc=0.5*fo/fO,beta=8.6;
   const I0=x=>{let s=1,t=1;for(let k=1;k<50;k++){t*=(x/(2*k))*(x/(2*k));s+=t}return s},ib=I0(beta),h=new Float64Array(L);let sum=0;
   for(let i=0;i<L;i++){const m=i-M,x=2*Math.PI*fc*m,r=m/M;h[i]=2*fc*(m===0?1:Math.sin(x)/x)*I0(beta*Math.sqrt(Math.max(0,1-r*r)))/ib;sum+=h[i]}
   for(let i=0;i<L;i++)h[i]/=sum;this.h=h;
  }
  this.bl=new Float64Array(this.h.length*2);this.br=new Float64Array(this.h.length*2);this.bp=0;
 }
 // ---------------- Effekte ----------------
 initFx(){
  const sr=this.sr,P=n=>1<<Math.ceil(Math.log2(n));
  this.cz=P(sr*.05);this.cL=new Float64Array(this.cz);this.cR=new Float64Array(this.cz);this.cw=0;this.cph=0;this.cfbL=0;this.cfbR=0;this.clpL=0;this.clpR=0;
  this.ap=new Float64Array(12);this.phfL=0;this.phfR=0;
  this.dz=P(sr*1.7);this.dL=new Float64Array(this.dz);this.dR=new Float64Array(this.dz);this.dw=0;this.dt=sr*.35;this.dlpL=0;this.dlpR=0;this.dhpL=0;this.dhpR=0;this.dph=0;
  const base=[29.7,37.1,41.1,43.7,53.3,59.9,67.7,73.1];
  this.rz=P(sr*.18);this.rv=base.map(()=>new Float64Array(this.rz));this.rw=0;this.rlp=new Float64Array(8);this.rbase=base;
  this.pz=P(sr*.13);this.pd=new Float64Array(this.pz);this.pw=0;
  this.ad=[142,107,379,277].map(ms=>({b:new Float64Array(P(sr*ms/48000*1.2+4)),n:Math.round(sr*ms/48000),w:0}));
  this.rph=0;this.ro=new Float64Array(8);this.rh=new Float64Array(8);this.oL=0;this.oR=0;this.ob=new Float64Array(2);
 }
 rd(b,mask,w,d){// Lesen mit kubischer Interpolation, d Samples Verzögerung
  const i=Math.floor(d),f=d-i;const x0=b[(w-i+1)&mask],x1=b[(w-i)&mask],x2=b[(w-i-1)&mask],x3=b[(w-i-2)&mask];
  const c1=.5*(x2-x0),c2=x0-2.5*x1+2*x2-.5*x3,c3=.5*(x3-x0)+1.5*(x1-x2);return((c3*f+c2)*f+c1)*f+x1}
 fxA(L,R){
  const p=this.g,sv=this.gs,sr=this.sr,t=p.fxa;this.oL=L;this.oR=R;if(!t)return;
  const m=sv[3],rate=sv[8],dep=sv[4],cm=this.cz-1;
  this.cph+=rate/sr;if(this.cph>=1)this.cph-=1;
  const tri=x=>1-4*Math.abs((x-Math.floor(x))-.5);
  let wl,wr;
  if(t===1){// Chorus (BBD-artig)
   const a=tri(this.cph),b=tri(this.cph+.5),base=.0072*sr,d=.0048*sr*dep;
   this.cL[this.cw]=L;this.cR[this.cw]=R;
   wl=this.rd(this.cL,cm,this.cw,base+d*a);wr=this.rd(this.cR,cm,this.cw,base+d*b);
   const k=.35;this.clpL+=(wl-this.clpL)*k;this.clpR+=(wr-this.clpR)*k;wl=this.clpL;wr=this.clpR;this.cw=(this.cw+1)&cm;
   this.oL=L*(1-m*.5)+wl*m;this.oR=R*(1-m*.5)+wr*m;return;
  }
  if(t===3){// Flanger
   const a=tri(this.cph),b=tri(this.cph+.25),base=.0006*sr,d=.0055*sr;
   this.cL[this.cw]=L+this.cfbL*.72*dep;this.cR[this.cw]=R+this.cfbR*.72*dep;
   wl=this.rd(this.cL,cm,this.cw,base+d*(.5+.5*a));wr=this.rd(this.cR,cm,this.cw,base+d*(.5+.5*b));
   this.cfbL=wl;this.cfbR=wr;this.cw=(this.cw+1)&cm;
   this.oL=L*(1-m*.5)+wl*m*.7;this.oR=R*(1-m*.5)+wr*m*.7;return;
  }
  // Phaser: 6 Allpässe je Kanal
  const ap=this.ap,sweep=(ph)=>{const f=180*Math.pow(2,(tri(ph)*.5+.5)*(2.2+3.2*dep));const g=Math.tan(Math.PI*Math.min(f,sr*.45)/sr);return(g-1)/(g+1)};
  const ca=sweep(this.cph),cb=sweep(this.cph+.25);
  let xl=L+this.phfL*.6*dep,xr=R+this.phfR*.6*dep;
  for(let k=0;k<6;k++){const yl=ca*xl+ap[k];ap[k]=xl-ca*yl;xl=yl;const yr=cb*xr+ap[k+6];ap[k+6]=xr-cb*yr;xr=yr}
  this.phfL=xl;this.phfR=xr;
  this.oL=L*(1-m*.5)+xl*m*.8;this.oR=R*(1-m*.5)+xr*m*.8;
 }
 fxB(L,R){
  const p=this.g,sv=this.gs,sr=this.sr,t=p.fxb;this.oL=L;this.oR=R;if(!t)return;
  const m=sv[5],fb=sv[6];
  if(t===1){// Stereo-Ping-Pong-Delay mit Bandbegrenzung im Rückweg
   const dm=this.dz-1,want=Math.min(1.5,Math.max(.02,sv[7]))*sr;this.dt+=(want-this.dt)*.0004;
   this.dph+=.35/sr;if(this.dph>=1)this.dph-=1;const wob=Math.sin(2*Math.PI*this.dph)*sr*.0004;
   const yl=this.rd(this.dL,dm,this.dw,this.dt+wob),yr=this.rd(this.dR,dm,this.dw,this.dt-wob);
   const lpk=.32;this.dlpL+=(yl-this.dlpL)*lpk;this.dlpR+=(yr-this.dlpR)*lpk;
   this.dhpL+=(this.dlpL-this.dhpL)*.01;this.dhpR+=(this.dlpR-this.dhpR)*.01;
   const g=fb*.92,inp=(L+R)*.5;
   this.dL[this.dw]=Math.tanh(inp+(this.dlpR-this.dhpR)*g);this.dR[this.dw]=Math.tanh((this.dlpL-this.dhpL)*g);this.dw=(this.dw+1)&dm;
   this.oL=L+yl*m;this.oR=R+yr*m;return;
  }
  // Raum / Halle: Vorverzögerung, Diffusion, 8-Kanal-FDN mit Dämpfung und leichter Modulation
  const hall=t===3,pm=this.pz-1;
  this.pd[this.pw]=(L+R)*.5;let x=this.pd[(this.pw-Math.floor(Math.min(.12,Math.max(0,sv[7]*.12))*sr))&pm];this.pw=(this.pw+1)&pm;
  for(const a of this.ad){const bm=a.b.length-1,dd=a.b[(a.w-a.n)&bm],y=-.6*x+dd;a.b[a.w]=x+.6*y;a.w=(a.w+1)&bm;x=y}
  const rm=this.rz-1,sc=hall?2.1:1,rt=hall?1.2+fb*fb*10:.3+fb*2.4,damp=hall?.32:.45;
  this.rph+=.6/sr;if(this.rph>=1)this.rph-=1;const mo=Math.sin(2*Math.PI*this.rph)*sr*.0008;
  const o=this.ro,h=this.rh;
  for(let k=0;k<8;k++){const len=this.rbase[k]*sc*sr/1000+(k<2?(k?-mo:mo):0);const y=this.rd(this.rv[k],rm,this.rw,len);
   const g=Math.pow(10,-3*len/(rt*sr));this.rlp[k]+=(y-this.rlp[k])*damp;o[k]=this.rlp[k]*g}
  // Hadamard-Mischung
  for(let k=0;k<8;k++)h[k]=o[k];for(let st=1;st<8;st<<=1)for(let i=0;i<8;i+=st<<1)for(let j=i;j<i+st;j++){const a=h[j],b=h[j+st];h[j]=a+b;h[j+st]=a-b}
  for(let k=0;k<8;k++)this.rv[k][this.rw]=h[k]*.35355+x*(k&1?.5:-.5);
  this.rw=(this.rw+1)&rm;
  const wl=(o[0]+o[2]+o[4]+o[6])*.5,wr=(o[1]+o[3]+o[5]+o[7])*.5;
  this.oL=L*(1-m*.4)+wl*m;this.oR=R*(1-m*.4)+wr*m;
 }
 // ---------------- Stimmen ----------------
 panic(){for(const v of this.V){v.act=false;v.gate=false;v.held=false;v.ae=0;v.ast=0;v.fst=0}this.stack=[];this.held=[];this.arpStop()}
 releaseAll(){for(const v of this.V)if(v.gate)this.rel(v);this.stack=[]}
 on(n,vel){
  if(this.g.arp){
   if(this.g.arpl&&this.latchHeld&&this.held.length===0){this.arpNotes=[];}
   this.latchHeld=false;
   if(!this.held.includes(n))this.held.push(n);
   if(!this.arpNotes.includes(n))this.arpNotes.push(n);
   this.arpVel=vel;if(this.arpIdx<0){this.arpCnt=0;this.arpIdx=0;this.arpDir=1;this.arpPos=-1}
   return;
  }
  this.von(n,vel);
 }
 off(n){
  if(this.g.arp){
   this.held=this.held.filter(x=>x!==n);
   if(this.g.arpl){if(this.held.length===0)this.latchHeld=true;return}
   this.arpNotes=this.arpNotes.filter(x=>x!==n);if(!this.arpNotes.length)this.arpStop();return;
  }
  this.voff(n);
 }
 arpStop(){if(this.arpOn>=0){this.voff(this.arpOn);this.arpOn=-1}this.arpNotes=[];this.arpIdx=-1;this.latchHeld=false}
 arpSeq(){
  const g=this.g,base=g.arpm===4?this.arpNotes.slice():this.arpNotes.slice().sort((a,b)=>a-b),seq=[];
  for(let o=0;o<(g.arpo||1);o++)for(const n of base)seq.push(n+12*o);
  if(g.arpm===1)seq.reverse();
  return seq;
 }
 arpTick(){
  if(!this.g.arp||!this.arpNotes.length)return;
  const g=this.g,tempo=this.hostTempo>0?this.hostTempo:g.tempo,spb=[1,2,3,4,6,8][g.arpr|0]||4,step=this.sr*60/(Math.max(20,tempo)*spb);
  if(this.arpCnt<=0){
   if(this.arpOn>=0){this.voff(this.arpOn);this.arpOn=-1}
   const seq=this.arpSeq();let n;
   if(g.arpm===3)n=seq[(Math.random()*seq.length)|0];
   else if(g.arpm===2){if(seq.length<2)n=seq[0];else{let i=this.arpPos+this.arpDir;if(i>=seq.length){this.arpDir=-1;i=seq.length-2}if(i<0){this.arpDir=1;i=Math.min(1,seq.length-1)}this.arpPos=i;n=seq[i]}}
   else{this.arpPos=(this.arpPos+1)%seq.length;n=seq[this.arpPos]}
   if(n!==undefined&&n<128){this.von(n,this.arpVel);this.arpOn=n}
   this.arpCnt+=step;this.arpGate=step*.5;
  }
  this.arpCnt--;
  if(this.arpOn>=0&&this.arpCnt<step-this.arpGate&&this.arpGate>0){this.voff(this.arpOn);this.arpOn=-1}
 }
 von(n,vel){
  const V=this.V,md=this.g.mode;
  if(md===0||md===3){
   let v=null;const N=md===3?Math.max(1,Math.min(6,this.g.mvoices|0)):8;
   for(let i=0;i<N;i++)if(V[i].gate&&V[i].note===n){v=V[i];break}
   if(!v&&md===3){// Multi: reihum, freie Stimme bevorzugt
    for(let k=0;k<N&&!v;k++){const x=V[(this.rr+k)%N];if(!x.act)v=x}
    for(let k=0;k<N&&!v;k++){const x=V[(this.rr+k)%N];if(!x.gate)v=x}
    if(!v)v=V[this.rr%N];this.rr=(v.i+1)%N;
   }
   if(!v){let b=Infinity;for(let i=0;i<N;i++){const x=V[i],sc=!x.act?x.age-1e12:!x.gate?x.age-1e9:x.age;if(sc<b){b=sc;v=x}}}
   v.layer=md===3?v.i:0;
   this.start(v,n,vel,0,true);
  }else{const leg=this.stack.length>0;this.stack=this.stack.filter(x=>x!==n);this.stack.push(n);this.mono(n,vel,!leg)}
  this.last=n;
 }
 voff(n){
  const md=this.g.mode;
  if(md===0||md===3){for(const v of this.V)if(v.gate&&v.note===n){if(this.sus)v.held=true;else this.rel(v)}return}
  const top=this.stack[this.stack.length-1];this.stack=this.stack.filter(x=>x!==n);
  if(this.stack.length){if(top===n){const m=this.stack[this.stack.length-1];this.mono(m,this.V[0].vel,false);this.last=m}}
  else for(const v of this.V)if(v.gate){if(this.sus)v.held=true;else this.rel(v)}
 }
 mono(n,vel,trig){const g=this.g,V=this.V;if(g.mode===1){V[0].layer=0;this.start(V[0],n,vel,0,trig)}else for(let i=0;i<V.length;i++){V[i].layer=0;this.start(V[i],n,vel,(i/(V.length-1)-.5)*2*g.udet,trig)}}
 start(v,n,vel,uo,trig){
  const L=this.Ls[v.layer];
  if(!L.p.gon)v.pitch=n;else if(!v.act)v.pitch=this.last;
  v.tgt=n;v.note=n;v.uo=uo;v.vel=vel;v.gate=true;v.held=false;v.act=true;v.age=++this.age;
  if(trig||v.ast===0||v.ast===3){v.fst=1;v.ast=1}
 }
 rel(v){v.gate=false;v.held=false;v.fst=3;v.ast=3}
 msg(m){switch(m.t){case'p':this.set(m.k,m.v,m.l===undefined?-1:m.l);break;case'all':this.setAll(m.p,m.ly);break;case'layer':this.setLayer(m.l,m.p);break;
  case'on':this.on(m.n,m.v);break;case'off':this.off(m.n);break;
  case'bend':this.bend=m.v;break;case'mod':this.mw=m.v;break;case'panic':this.panic();break;case'tempo':this.hostTempo=m.v;break;
  case'sus':this.sus=m.v;if(!m.v)for(const v of this.V)if(v.held)this.rel(v);break}}
 lfo(L,rate,w){L.ph+=rate/this.sr;if(L.ph>=1){L.ph-=1;L.sh=Math.random()*2-1}const t=L.ph;
  const r=w===0?1-4*Math.abs(t-.5):w===1?(t<.5?1:-1):w===2?1-2*t:w===3?2*t-1:L.sh;L.o+=(r-L.o)*.08;return L.o}
 render(OL,OR,n){
  const g=this.g,gs=this.gs,gt=this.gt,sa=this.sa,V=this.V,os=this.os,fO=this.fO,h=this.h,Lh=h.length,bl=this.bl,br=this.br,tl=this.tl,tr=this.tr,rnd=Math.random,Ls=this.Ls;
  const T=x=>x<-3?-1:x>3?1:x*(27+x*x)/(27+9*x*x);
  const P2=Engine.P2,e2=x=>{if(x<-60)x=-60;else if(x>60)x=60;const i=Math.floor(x),f=x-i;return(1+f*(.6951+f*(.2262+f*.0787)))*P2[i+64]};
  // tanh(x)/x, passend zu T: nichtlineare Leitwerte der Transistorstufen
  const G=x=>{const a=x*x;return a<9?(27+a)/(27+9*a):1/Math.sqrt(a)};
  const fr=x=>x-Math.floor(x);
  const blep=(t,dt)=>{if(t<dt){t/=dt;return t+t-t*t-1}if(t>1-dt){t=(t-1)/dt;return t*t+t+t+1}return 0};
  const blamp=(t,dt)=>{if(t<dt){t=t/dt-1;return -t*t*t/3}if(t>1-dt){t=(t-1)/dt+1;return t*t*t/3}return 0};
  const osc=(t,dt,wt,ws,wq,pw,ns)=>{let y=0;
   if(wt>0)y+=wt*(2*Math.abs(2*t-1)-1+4*dt*(blamp(fr(t+.5),dt)-(ns?0:blamp(t,dt))));
   if(ws>0)y+=ws*(2*t-1-(ns?0:blep(t,dt)));
   if(wq>0)y+=wq*((t<pw?1:-1)+(ns?0:blep(t,dt))-blep(fr(t+1-pw),dt)+1-2*pw);return y};
  const naive=(t,wt,ws,wq,pw)=>wt*(2*Math.abs(2*t-1)-1)+ws*(2*t-1)+wq*((t<pw?1:-1)+1-2*pw);
  const W=(w,o)=>{w=w<0?0:w>3?3:w;if(w<1){o[0]=1-w;o[1]=w;o[2]=0;o[3]=.5}else if(w<2){o[0]=0;o[1]=2-w;o[2]=w-1;o[3]=.5}else{o[0]=0;o[1]=0;o[2]=1;o[3]=.5-.42*(w-2)}};
  const w1=this.w1,w2=this.w2,wv=this.wv,md=g.mode,vg=md===2?.14:md===1?.55:.28,dp=this.dp,dk=this.dk,cmax=this.cmax,ea=this.ea,PI=Math.PI;
  const nL=md===3?Math.max(1,Math.min(6,g.mvoices|0)):1,NSL=Engine.LSK.length,NSG=Engine.GSK.length;
  const fmax=Math.tan(PI*cmax/fO),hmax=Math.tan(PI*Math.min(.42*fO,30000)/fO);
  for(let i=0;i<n;i++){
   this.arpTick();
   for(let q=0;q<NSG;q++)gs[q]+=(gt[q]-gs[q])*sa;
   const mw=this.mw;
   for(let l=0;l<nL;l++){const L=Ls[l],p=L.p,sv=L.sv,tg=L.tg;for(let q=0;q<NSL;q++)sv[q]+=(tg[q]-sv[q])*sa;
    const l1=this.lfo(L.L1,p.l1rate,p.l1wave),l2=this.lfo(L.L2,p.l2rate,p.l2wave);
    L.lP=l1*p.l1pitch*p.l1pitch*12+l2*p.l2pitch*p.l2pitch*12*mw;L.lF=l1*p.l1filt*4+l2*p.l2filt*4*mw;L.lW=(l1*p.l1pwm+l2*p.l2pwm*mw)*1.5}
   const sp=gs[2];
   tl.fill(0);tr.fill(0);
   for(let vi=0;vi<V.length;vi++){const v=V[vi];if(!v.act)continue;const te=v.te,L=Ls[v.layer],p=L.p,sv=L.sv;
    if(v.fst===1){v.fe+=(1.3-v.fe)*L.cfa*te;if(v.fe>=1){v.fe=1;v.fst=2}}else if(v.fst===2)v.fe+=(p.fs-v.fe)*L.cfd*te;else if(v.fst===3)v.fe-=v.fe*L.cfr*te;
    if(v.ast===1){v.ae+=(1.3-v.ae)*L.caa*te;if(v.ae>=1){v.ae=1;v.ast=2}}else if(v.ast===2)v.ae+=(p.as-v.ae)*L.cad*te;
    else if(v.ast===3){v.ae-=v.ae*L.car*te;if(v.ae<2e-5){v.ae=0;v.ast=0;v.fst=0;v.act=false;continue}}
    v.pitch+=(v.tgt-v.pitch)*L.gc;
    if(rnd()<dp){v.ta=rnd()*2-1;v.tb=rnd()*2-1;v.tc=rnd()*2-1}
    v.da+=(v.ta-v.da)*dk;v.db+=(v.tb-v.db)*dk;v.dc+=(v.tc-v.dc)*dk;
    v.ja+=(rnd()-.5)*.02-v.ja*.01;v.jb+=(rnd()-.5)*.02-v.jb*.01;
    const an=p.analog,sync=p.sync,slope=p.slope,lP=L.lP,lW=L.lW;
    const drv=sv[2]*.5,post=1.15/Math.pow(drv,.3),mk=1+1.1*sv[1]*sv[1];
    // Poly Mod: Quellen Filterhüllkurve und Oszillator 2 (bipolar), Ziele Freq A, Shape A, LPF, HPF
    const pmF=sv[16],pmO=sv[17]*Math.abs(sv[17]),dFreq=p.pmfreq,dShape=p.pmshape,dL=p.pmlpf,dH=p.pmhpf;
    const audioPM=Math.abs(pmO)>1e-4,hk=2-1.94*sv[14];
    W(sv[9]+lW,w2);
    const vf=1-p.vel+p.vel*v.vel,pe=pmF*v.fe*vf;
    const nb=v.pitch+v.uo+this.bend*g.bendr+lP-69;
    const fA=dFreq&&!sync,fB=dFreq&&sync;// bei Hard-Sync wirkt Freq auf den synchronisierten Oszillator
    let dt1=440*Math.pow(2,(nb+(v.c1+v.da*.12+v.ja*.05)*an)/12+p.o1oct+(fA?pe*5:0))/fO;
    const n2=(p.o2kt?v.pitch:60)+v.uo+this.bend*g.bendr+lP-69-(p.o2lo?96:0);
    let dt2=440*Math.pow(2,(n2+sv[10]+(v.c2+v.db*.12+v.jb*.05)*an)/12+p.o2oct+(fB?pe*5:0))/fO;
    if(dt1>.45)dt1=.45;if(dt2>.45)dt2=.45;
    const sh1=sv[8]+lW+(dShape?pe*1.5:0);W(sh1,w1);
    const rc=sv[1]>.75?(sv[1]-.75)*.2:0;
    let co=Math.pow(2,sv[0]+rc+sv[12]*(v.note-60)/12+sv[11]*v.fe*vf+L.lF+(v.dc*.12+v.tcf)*an+(dL?pe*5:0));
    if(co<8)co=8;else if(co>cmax)co=cmax;
    let hc=Math.pow(2,sv[13]+p.hkbd*(v.note-60)/12+sv[15]*v.fe*vf+(dH?pe*5:0));
    if(hc<8)hc=8;else if(hc>.42*fO)hc=.42*fO;
    const f0b=Math.tan(PI*co/fO),hg0=Math.tan(PI*Math.min(hc,30000)/fO),r=5.2*sv[1]*v.tr,amp=v.ae*vf*vg*mk*Math.pow(10,sv[18]/20),bias=v.bias*an;
    if(v.spc!==sp){v.spc=sp;v.pl=Math.cos((v.pos*sp+1)*PI/4)*1.41421;v.pr=Math.sin((v.pos*sp+1)*PI/4)*1.41421}const pl=v.pl,pr=v.pr;
    const hpOn=hc>20.5||(dH&&audioPM);
    let a1=w1[0],b1=w1[1],c1=w1[2],q1=w1[3];const a2=w2[0],b2=w2[1],c2=w2[2],q2=w2[3];
    let f=f0b,hg=hg0,dt1j=dt1;
    for(let j=0;j<os;j++){
     if(audioPM){// Oszillator 2 moduliert mit Audiorate (Vorsample)
      const m=v.o2d*pmO;
      if(fA){dt1j=dt1*e2(m*5);if(dt1j>.45)dt1j=.45}
      if(dShape){W(sh1+m*1.5,wv);a1=wv[0];b1=wv[1];c1=wv[2];q1=wv[3]}
      if(dL){f=f0b*e2(m*5);if(f>fmax)f=fmax}
      if(dH){hg=hg0*e2(m*5);if(hg>hmax)hg=hmax}
     }
     let t=v.p1+dt1j,w=false,d=0;if(t>=1){t-=1;w=true;d=t/dt1j}v.p1=t;
     const o1=v.o1d;v.o1d=osc(t,dt1j,a1,b1,c1,q1,false);
     let sbc=v.sq;
     if(w){const nq=-v.sq,hj=nq-v.sq;v.sq=nq;sbc=nq+.5*hj*(2*d-d*d-1);v.sd+=.5*hj*d*d}
     const sb=v.sd;v.sd=sbc;
     let t2,o2c;
     if(w&&sync){const pe2=fr(v.p2+dt2*(1-d)),hj=naive(0,a2,b2,c2,q2)-naive(pe2,a2,b2,c2,q2);t2=d*dt2;o2c=osc(t2,dt2,a2,b2,c2,q2,true)+.5*hj*(2*d-d*d-1);v.o2d+=.5*hj*d*d}
     else{t2=v.p2+dt2;if(t2>=1)t2-=1;o2c=osc(t2,dt2,a2,b2,c2,q2,false)}
     v.p2=t2;const o2=v.o2d;v.o2d=o2c;
     v.e1+=(o1-v.e1)*ea;v.e2+=(o2-v.e2)*ea;v.e3+=(sb-v.e3)*ea;
     const wn=rnd()*2-1;v.nl+=(wn-v.nl)*.35;
     let x=(sv[3]*v.e1+sv[4]*v.e3+sv[5]*v.e2+sv[6]*v.nl*1.6+sv[7]*v.fb*1.8)*drv+bias+wn*3e-4;
     if(hpOn){const a=1/(1+hg*(hg+hk)),b=hg*a,c=hg*b,v3=x-v.h2,y1=a*v.h1+b*v3,y2=v.h2+b*v.h1+c*v3;
      v.h1=2*y1-v.h1;v.h1=T(v.h1*.5)*2;v.h2=2*y2-v.h2;x=x-hk*y1-y2}
     const s0=v.s0,s1=v.s1,s2=v.s2,s3=v.s3;
     const t0=G(x-r*s3),t1=G(s0),t2g=G(s1),t3=G(s2),t4=G(s3);
     const g0=1/(1+f*t1),g1=1/(1+f*t2g),g2=1/(1+f*t3),g3=1/(1+f*t4);
     const f3=f*t3*g3,ff2=f*t2g*g2*f3,f1=f*t1*g1*ff2,f0=f*t0*g0*f1;
     const y3=(g3*s3+f3*g2*s2+ff2*g1*s1+f1*g0*s0+f0*x)/(1+r*f0);
     const xx=t0*(x-r*y3),y0=t1*g0*(s0+f*xx),y1=t2g*g1*(s1+f*y0),y2=t3*g2*(s2+f*y1),f2=2*f;
     v.s0=s0+f2*(xx-y0);v.s1=s1+f2*(y0-y1);v.s2=s2+f2*(y1-y2);v.s3=s3+f2*(t4*y2-y3);
     const y=(slope===4?y3:slope===3?y2:slope===2?y1:y0)*post;
     v.fb=y;const ya=y*amp;tl[j]+=ya*pl;tr[j]+=ya*pr;
    }
   }
   if(gs[1]>.002){const dd=1+gs[1]*gs[1]*24,b=.18*gs[1],tb=T(b),mx=Math.min(1,gs[1]*8),gg=1.1/Math.pow(dd,.42);
    for(let j=0;j<os;j++){const a=tl[j],c=tr[j];tl[j]=a+((T(a*dd+b)-tb)*gg-a)*mx;tr[j]=c+((T(c*dd+b)-tb)*gg-c)*mx}}
   let yl=0,yr=0;
   if(os===1){yl=tl[0];yr=tr[0]}
   else{let bp=this.bp;for(let j=0;j<os;j++){if(--bp<0)bp=Lh-1;bl[bp]=bl[bp+Lh]=tl[j];br[bp]=br[bp+Lh]=tr[j]}this.bp=bp;for(let q=0;q<Lh;q++){yl+=h[q]*bl[bp+q];yr+=h[q]*br[bp+q]}}
   this.fxA(yl,yr);this.fxB(this.oL,this.oR);yl=this.oL;yr=this.oR;
   const hiss=Ls[0].p.analog*4e-5;yl+=(rnd()-.5)*hiss;yr+=(rnd()-.5)*hiss;
   const gain=gs[0]*gs[0]*1.8;
   const out=this.ob;out[0]=yl;out[1]=yr;
   for(let c=0;c<2;c++){let yd=out[c]-this.dx[c]+.9995*this.dy[c];if(Math.abs(yd)<1e-20)yd=0;this.dx[c]=out[c];this.dy[c]=yd;
    let o=yd*gain;const ao=o<0?-o:o;if(ao>.85)o=(o<0?-1:1)*(.85+.15*T((ao-.85)/.15));out[c]=o}
   OL[i]=out[0];OR[i]=out[1];
  }
 }
}
