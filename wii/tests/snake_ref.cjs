const fs=require('fs'),html=fs.readFileSync(process.argv[2],'utf8'),from=+process.argv[3],to=+process.argv[4];
const sc=html.slice(html.indexOf('const DX = '),html.indexOf('/* =========================================================================\n   DRAWING'));
const clamp=(v,a,b)=>v<a?a:v>b?b:v;
// the seed is inside a closure: a copy of it is kept for the comparison
const src=sc.replace(/function mulberry32\(a\) \{ return function \(\) \{/,'function mulberry32(a) { return function () { RS.v = (a + 0x6D2B79F5) | 0;').replace(/const KEY[\s\S]*?\/\* ---------- seeded/,'/* ---------- seeded');
const RS={v:0};
const M=new Function('clamp','RS',src+'\nreturn {makeSim,step,pushDir,dailyIndex,daySeed,RULES,DAILY,SPEEDS,SIZES,FRUITS,ranking:null};')(clamp,RS);
const rsrc=html.slice(html.indexOf('function ranking(S)'),html.indexOf('function paintHud'));
const ranking=new Function(rsrc+'return ranking;')();
const out=[];
if(from===0)for(let y=2026;y<2029;y++)for(let m=0;m<12;m++)for(let d=1;d<=28;d++)out.push(`D ${M.dailyIndex(y,m,d)} ${M.daySeed(y,m,d)}`);
let z=0;const lr=n=>{z=(Math.imul(z,1103515245)+12345)>>>0;return (z>>>16)%n;};
let H=0;const h=v=>{H=Math.imul(H^(v|0),16777619)>>>0;};
const W=[13,17,24,30],HH=[11,15,19,22],MS=[165,125,92,66],F=[1,3,5],G=[.14,.4];
const K={wall:1,self:2,snake:3,head:4,poison:5},E={eat:0,gold:1,portal:2,poison:3,flip:4,die:5,spawn:6,wall:7};
for(let g=from;g<to;g++){
  z=(g*7919+1)>>>0;const n=lr(3)?1+lr(6):1,sz=lr(4),rules={};for(let i=0;i<12;i++)if(lr(4)===0)rules[M.RULES[i].k]=1;
  const allbot=lr(2),p=[];for(let i=0;i<n;i++){const b=allbot||(i>0&&lr(3)>0);p.push({name:'x',skin:i,bot:!!b,skill:lr(3)});}
  const fruitN=F[lr(3)],ms=MS[lr(4)],seed=Math.imul(g,2654435761)>>>0,time=lr(3)?0:60+lr(60),match=n===1?'solo':['survival','score'][lr(2)],goldRate=G[lr(2)];
  const S=M.makeSim({w:W[sz],h:HH[sz],rules,fruitN,ms,seed,time,match,goldRate,players:p});let k=0;
  for(;k<3000&&!S.over;k++){
    for(let i=0;i<n;i++)if(!S.snakes[i].bot&&lr(3)===0)M.pushDir(S,S.snakes[i],lr(4));
    if(n>2&&lr(900)===0){const i=lr(n);S.snakes[i].left=true;S.snakes[i].alive=false;}
    M.step(S);
    H=2166136261;h(S.tick);h(Math.trunc(S.ms*1000));h(Math.trunc(S.t));h(S.over?1:0);h(S.won?1:0);h(S.timeUp?1:0);h(S.fruits.length);h(S.walls.size);h(RS.v);
    for(const f of S.fruits){h(f.t.charCodeAt(0));h(f.c);h(f.p||0);h(f.exp||0);}
    for(const c of S.walls)h(c);
    for(let i=0;i<S.n;i++)if(S.rocks.has(i))h(i);
    for(const s of S.snakes){h(s.body.length);h(s.dir);h(s.alive?1:0);h(s.score);h(s.grow);h(K[s.kill]||0);h(s.q.length);h(s.dieOrder);for(const c of s.body)h(c);for(const c of s.prev)h(c);}
    for(const e of S.ev){h(E[e.t]);h(e.s?e.s.i:-1);}
    for(const s of ranking(S))h(s.i);
    out.push(`${g} ${S.tick} ${H.toString(16).padStart(8,'0')}`);
  }
  let ru=0;M.RULES.forEach((r,i)=>{if(rules[r.k])ru|=1<<i;});
  out.push(`G ${g} n${n} r${ru} sc${S.snakes[0].score} len${S.snakes[0].body.length} t${S.tick} over${S.over?1:0}`);
}
process.stdout.write(out.join('\n')+'\n');
