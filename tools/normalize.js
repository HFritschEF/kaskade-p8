// Misst jedes Preset mit der echten Engine und schreibt den Patch-Pegel (plev), sodass alle ähnlich laut sind.
// Aufruf: node tools/normalize.js lib.json > levels.json
const fs=require('fs'),path=require('path');
const Engine=eval('('+fs.readFileSync(path.join(__dirname,'../web/engine.js'),'utf8')+')');
const lib=JSON.parse(fs.readFileSync(process.argv[2],'utf8'));
const TARGET=-17, SR=48000;
const out=[];
for(const cat of lib.cats){
 const lv=[];
 for(const pr of cat.presets){
  const vals={...lib.defaults,...pr.v,plev:0,os:2,vol:.7,analog:0};
  const e=new Engine(SR,vals);
  const mono=vals.mode>0&&!vals.arp, notes=cat.name==='Bass'?[36]:mono?[60]:vals.arp?[48,52,55]:[48,55,60,64];
  for(const n of notes)e.msg({t:'on',n,v:.85});
  const hold=vals.aa>.6||vals.arp?3.5:2.0, B=128, L=new Float32Array(B), R=new Float32Array(B), perc=vals.as<.25&&vals.ad<2,win=Math.round((perc?.12:.4)*SR/B);
  let best=-200,acc=[],peak=0;
  for(let b=0;b<Math.round((hold+.5)*SR/B);b++){
   if(b===Math.round(hold*SR/B))for(const n of notes)e.msg({t:'off',n});
   e.render(L,R,B);let s=0;for(let i=0;i<B;i++){s+=L[i]*L[i]+R[i]*R[i];peak=Math.max(peak,Math.abs(L[i]),Math.abs(R[i]))}
   acc.push(s/(2*B));if(acc.length>win)acc.shift();
   if(acc.length===win){const db=10*Math.log10(acc.reduce((a,c)=>a+c,0)/win+1e-30);if(db>best)best=db}
  }
  const plev=Math.max(-24,Math.min(18,(perc?-2.5:0)+Math.round((TARGET-best)*10)/10));
  lv.push({name:pr.name,measured:+best.toFixed(1),peak:+peak.toFixed(2),plev});
 }
 out.push({cat:cat.name,levels:lv});
}
console.log(JSON.stringify(out,null,1));
