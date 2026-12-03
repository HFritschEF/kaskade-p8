class Engine{
 constructor(sr,init){
  this.sr=sr;this.p={};this.s={};this.os=0;
  this.SK=['lcut','res','drive','m1','msub','m2','mnoise','mfb','o1wave','o2wave','o2freq','vol','feg','kbd'];
  this.sa=1-Math.exp(-1/(0.012*sr));
  this.V=[];for(let i=0;i<8;i++)this.V.push(this.nv());
  this.L1={ph:0,sh:0,o:0};this.L2={ph:.25,sh:0,o:0};
  this.bend=0;this.mw=0;this.sus=false;this.stack=[];this.age=0;this.last=60;
  this.dx=0;this.dy=0;this.dp=1/(0.35*sr);this.dk=1/(0.5*sr);this.w1=[0,1,0,.5];this.w2=[0,1,0,.5];
  this.setAll(init);if(!this.os)this.setOS(4);
 }
 nv(){const r=Math.random,g=()=>(r()+r()+r()-1.5)/1.5;
  return{note:60,vel:1,gate:false,act:false,held:false,age:0,pitch:60,tgt:60,uo:0,p1:r(),p2:r(),ps:0,sq:1,sd:0,o1d:0,o2d:0,
   fe:0,fst:0,ae:0,ast:0,s0:0,s1:0,s2:0,s3:0,fb:0,da:0,db:0,dc:0,ta:0,tb:0,tc:0,ja:0,jb:0,nl:0,e1:0,e2:0,e3:0,
   c1:g()*.02,c2:g()*.02,tcf:g()*.05,te:1+g()*.05,tr:1+g()*.03,bias:.015+r()*.025}}
 setAll(o){for(const k in o)this.set(k,o[k]);for(const k of this.SK)this.s[k]=this.p[k];}
 set(k,v){
  const p=this.p,sr=this.sr,pm=p.mode;p[k]=v;
  if(k==='cut')p.lcut=Math.log2(Math.max(v,1));
  if(k==='os'){this.setOS(v);return}
  if(k==='mode'&&pm!==undefined&&pm!==v)this.panic();
  const c=(t,f)=>1-Math.exp(-f/(Math.max(t||0,1e-4)*sr));
  this.cfa=c(p.fa,1.4663);this.cfd=c(p.fd,3.5);this.cfr=c(p.fr,3.5);
  this.caa=c(p.aa,1.4663);this.cad=c(p.ad,3.5);this.car=c(p.ar,3.5);
  this.gc=p.gon?c(p.glide,3):1;
 }
 setOS(n){
  n=n|0;if(n<1||n===this.os)return;this.os=n;const fo=this.sr,fO=fo*n;this.fO=fO;
  this.cmax=Math.min(0.42*fO,40000);this.ea=1-Math.exp(-2*Math.PI*Math.min(38000,0.4*fO)/fO);this.tmp=new Float64Array(n);
  if(n===1)this.h=new Float64Array([1]);
  else{
   const fp=Math.min(20000,0.42*fo),fs=fo-fp,df=(fs-fp)/fO,L=Math.ceil(82/(2.285*2*Math.PI*df))|1,M=(L-1)/2,fc=0.5*fo/fO,beta=8.6;
   const I0=x=>{let s=1,t=1;for(let k=1;k<50;k++){t*=(x/(2*k))*(x/(2*k));s+=t}return s},ib=I0(beta),h=new Float64Array(L);let sum=0;
   for(let i=0;i<L;i++){const m=i-M,x=2*Math.PI*fc*m,r=m/M;h[i]=2*fc*(m===0?1:Math.sin(x)/x)*I0(beta*Math.sqrt(Math.max(0,1-r*r)))/ib;sum+=h[i]}
   for(let i=0;i<L;i++)h[i]/=sum;this.h=h;
  }
  this.buf=new Float64Array(this.h.length*2);this.bp=0;
 }
 panic(){for(const v of this.V){v.act=false;v.gate=false;v.held=false;v.ae=0;v.ast=0;v.fst=0}this.stack=[]}
 on(n,vel){
  const V=this.V;
  if(this.p.mode===0){
   let v=null;for(const x of V)if(x.gate&&x.note===n){v=x;break}
   if(!v){let b=Infinity;for(const x of V){const sc=!x.act?x.age-1e12:!x.gate?x.age-1e9:x.age;if(sc<b){b=sc;v=x}}}
   this.start(v,n,vel,0,true);
  }else{const leg=this.stack.length>0;this.stack=this.stack.filter(x=>x!==n);this.stack.push(n);this.mono(n,vel,!leg)}
  this.last=n;
 }
 mono(n,vel,trig){const p=this.p,V=this.V;if(p.mode===1)this.start(V[0],n,vel,0,trig);else for(let i=0;i<V.length;i++)this.start(V[i],n,vel,(i/(V.length-1)-.5)*2*p.udet,trig)}
 start(v,n,vel,uo,trig){
  if(!this.p.gon)v.pitch=n;else if(!v.act)v.pitch=this.last;
  v.tgt=n;v.note=n;v.uo=uo;v.vel=vel;v.gate=true;v.held=false;v.act=true;v.age=++this.age;
  if(trig||v.ast===0||v.ast===3){v.fst=1;v.ast=1}
 }
 off(n){
  if(this.p.mode===0){for(const v of this.V)if(v.gate&&v.note===n){if(this.sus)v.held=true;else this.rel(v)}return}
  const top=this.stack[this.stack.length-1];this.stack=this.stack.filter(x=>x!==n);
  if(this.stack.length){if(top===n){const m=this.stack[this.stack.length-1];this.mono(m,this.V[0].vel,false);this.last=m}}
  else for(const v of this.V)if(v.gate){if(this.sus)v.held=true;else this.rel(v)}
 }
 rel(v){v.gate=false;v.held=false;v.fst=3;v.ast=3}
 msg(m){switch(m.t){case'p':this.set(m.k,m.v);break;case'all':this.setAll(m.p);break;case'on':this.on(m.n,m.v);break;case'off':this.off(m.n);break;
  case'bend':this.bend=m.v;break;case'mod':this.mw=m.v;break;case'panic':this.panic();break;
  case'sus':this.sus=m.v;if(!m.v)for(const v of this.V)if(v.held)this.rel(v);break}}
 lfo(L,rate,w){L.ph+=rate/this.sr;if(L.ph>=1){L.ph-=1;L.sh=Math.random()*2-1}const t=L.ph;
  const r=w===0?1-4*Math.abs(t-.5):w===1?(t<.5?1:-1):w===2?1-2*t:w===3?2*t-1:L.sh;L.o+=(r-L.o)*.08;return L.o}
 render(OL,OR,n){
  const p=this.p,s=this.s,SK=this.SK,sa=this.sa,V=this.V,os=this.os,fO=this.fO,h=this.h,Lh=h.length,buf=this.buf,tmp=this.tmp,rnd=Math.random;
  const T=x=>x<-3?-1:x>3?1:x*(27+x*x)/(27+9*x*x);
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
  const w1=this.w1,w2=this.w2,vg=p.mode===2?.14:p.mode===1?.55:.28,sync=p.sync,slope=p.slope,an=p.analog,dp=this.dp,dk=this.dk,cmax=this.cmax,ea=this.ea,PI=Math.PI;
  for(let i=0;i<n;i++){
   for(let q=0;q<SK.length;q++){const k=SK[q];s[k]+=(p[k]-s[k])*sa}
   const l1=this.lfo(this.L1,p.l1rate,p.l1wave),l2=this.lfo(this.L2,p.l2rate,p.l2wave),mw=this.mw;
   const lP=l1*p.l1pitch*p.l1pitch*12+l2*p.l2pitch*p.l2pitch*12*mw,lF=l1*p.l1filt*4+l2*p.l2filt*4*mw,lW=(l1*p.l1pwm+l2*p.l2pwm*mw)*1.5;
   W(s.o1wave+lW,w1);W(s.o2wave+lW,w2);
   const drv=s.drive*.5,post=1.15/Math.pow(drv,.3),mk=1+1.1*s.res*s.res;
   tmp.fill(0);
   for(let vi=0;vi<V.length;vi++){const v=V[vi];if(!v.act)continue;const te=v.te;
    if(v.fst===1){v.fe+=(1.3-v.fe)*this.cfa*te;if(v.fe>=1){v.fe=1;v.fst=2}}else if(v.fst===2)v.fe+=(p.fs-v.fe)*this.cfd*te;else if(v.fst===3)v.fe-=v.fe*this.cfr*te;
    if(v.ast===1){v.ae+=(1.3-v.ae)*this.caa*te;if(v.ae>=1){v.ae=1;v.ast=2}}else if(v.ast===2)v.ae+=(p.as-v.ae)*this.cad*te;
    else if(v.ast===3){v.ae-=v.ae*this.car*te;if(v.ae<2e-5){v.ae=0;v.ast=0;v.fst=0;v.act=false;continue}}
    v.pitch+=(v.tgt-v.pitch)*this.gc;
    if(rnd()<dp){v.ta=rnd()*2-1;v.tb=rnd()*2-1;v.tc=rnd()*2-1}
    v.da+=(v.ta-v.da)*dk;v.db+=(v.tb-v.db)*dk;v.dc+=(v.tc-v.dc)*dk;
    v.ja+=(rnd()-.5)*.02-v.ja*.01;v.jb+=(rnd()-.5)*.02-v.jb*.01;
    const nb=v.pitch+v.uo+this.bend*p.bendr+lP-69;
    let dt1=440*Math.pow(2,(nb+(v.c1+v.da*.12+v.ja*.05)*an)/12+p.o1oct)/fO,dt2=440*Math.pow(2,(nb+s.o2freq+(v.c2+v.db*.12+v.jb*.05)*an)/12+p.o2oct)/fO;
    if(dt1>.45)dt1=.45;if(dt2>.45)dt2=.45;const dts=dt1*.5;
    const vf=1-p.vel+p.vel*v.vel;
    const rc=s.res>.75?(s.res-.75)*.2:0;
    let co=Math.pow(2,s.lcut+rc+s.kbd*(v.note-60)/12+s.feg*v.fe*vf+lF+(v.dc*.12+v.tcf)*an);
    if(co<8)co=8;else if(co>cmax)co=cmax;
    const f=Math.tan(PI*co/fO),f2=2*f,r=5.2*s.res*v.tr,amp=v.ae*vf*vg*mk,bias=v.bias*an;
    const a1=w1[0],b1=w1[1],c1=w1[2],q1=w1[3],a2=w2[0],b2=w2[1],c2=w2[2],q2=w2[3];
    for(let j=0;j<os;j++){
     // Oszillator 1 (+ phasenstarrer Sub als Flipflop)
     let t=v.p1+dt1,w=false,d=0;if(t>=1){t-=1;w=true;d=t/dt1}v.p1=t;
     const o1=v.o1d;v.o1d=osc(t,dt1,a1,b1,c1,q1,false);
     let sbc=v.sq;
     if(w){const nq=-v.sq,hj=nq-v.sq;v.sq=nq;sbc=nq+.5*hj*(2*d-d*d-1);v.sd+=.5*hj*d*d}
     const sb=v.sd;v.sd=sbc;
     // Oszillator 2 mit bandbegrenztem Hard-Sync
     let t2,o2c;
     if(w&&sync){const pe=fr(v.p2+dt2*(1-d)),hj=naive(0,a2,b2,c2,q2)-naive(pe,a2,b2,c2,q2);t2=d*dt2;o2c=osc(t2,dt2,a2,b2,c2,q2,true)+.5*hj*(2*d-d*d-1);v.o2d+=.5*hj*d*d}
     else{t2=v.p2+dt2;if(t2>=1)t2-=1;o2c=osc(t2,dt2,a2,b2,c2,q2,false)}
     v.p2=t2;const o2=v.o2d;v.o2d=o2c;
     // endliche Flankensteilheit der VCOs
     v.e1+=(o1-v.e1)*ea;v.e2+=(o2-v.e2)*ea;v.e3+=(sb-v.e3)*ea;
     const wn=rnd()*2-1;v.nl+=(wn-v.nl)*.35;
     const x=(s.m1*v.e1+s.msub*v.e3+s.m2*v.e2+s.mnoise*v.nl*1.6+s.mfb*v.fb*1.8)*drv+bias+wn*3e-4;
     // Transistor-Ladder, Zero-Delay-Feedback, nichtlinear (linearisierte Leitwerte je Sample)
     const s0=v.s0,s1=v.s1,s2=v.s2,s3=v.s3;
     const t0=G(x-r*s3),t1=G(s0),t2g=G(s1),t3=G(s2),t4=G(s3);
     const g0=1/(1+f*t1),g1=1/(1+f*t2g),g2=1/(1+f*t3),g3=1/(1+f*t4);
     const f3=f*t3*g3,ff2=f*t2g*g2*f3,f1=f*t1*g1*ff2,f0=f*t0*g0*f1;
     const y3=(g3*s3+f3*g2*s2+ff2*g1*s1+f1*g0*s0+f0*x)/(1+r*f0);
     const xx=t0*(x-r*y3),y0=t1*g0*(s0+f*xx),y1=t2g*g1*(s1+f*y0),y2=t3*g2*(s2+f*y1);
     v.s0=s0+f2*(xx-y0);v.s1=s1+f2*(y0-y1);v.s2=s2+f2*(y1-y2);v.s3=s3+f2*(t4*y2-y3);
     const y=(slope===4?y3:slope===3?y2:slope===2?y1:y0)*post;
     v.fb=y;tmp[j]+=y*amp;
    }
   }
   let y=0;
   if(os===1)y=tmp[0];
   else{let bp=this.bp;for(let j=0;j<os;j++){if(--bp<0)bp=Lh-1;buf[bp]=buf[bp+Lh]=tmp[j]}this.bp=bp;for(let q=0;q<Lh;q++)y+=h[q]*buf[bp+q]}
   y+=(rnd()-.5)*an*4e-5;
   let yd=y-this.dx+.9995*this.dy;if(Math.abs(yd)<1e-20)yd=0;this.dx=y;this.dy=yd;
   let o=yd*s.vol*s.vol*1.8;const ao=o<0?-o:o;if(ao>.85)o=(o<0?-1:1)*(.85+.15*T((ao-.85)/.15));OL[i]=o;OR[i]=o;
  }
 }
}
