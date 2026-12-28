// Studies of a window that holds together: the approved Home view, every control where it is, with the panels joined in four ways.
// OUT=<dir> node connected.mjs writes <name>.html (for shot.sh) and project/ (for the canvas).
import fs from 'node:fs';import path from 'node:path';import{fileURLToPath}from'node:url';
import*as k from'./kit.mjs';import*as v from'./synth.mjs';
const{OR,PU,BL,GR,IV,CY,YE,WH,n,R,C,P,F,G,ln,sm,fade,lgU,rgU,def,well,O,lerp}=k,{W,H,look}=v,plain={...look};
const none=()=>'';
const face=(x,y,w,h,r,top='#29272e',low='#1a191e')=>R(x,y+4,w,h,r,'#000','opacity=".34" filter="url(#sh)"')+R(x,y,w,h,r,lgU(0,y,0,y+h,[[0,top],[1,low]]))+R(x+.5,y+.5,w-1,h-1,r-.5,'none',`stroke="${lgU(0,y,0,y+h,[[0,'#8a8794',.4],[.3,'#6a6773',.18],[1,'#55525c',.14]])}"`);
const down=(x,y0,y1,o=.15)=>fade(x,y0,x,y1,'#fff',o),across=(y,x0,x1,o=.13)=>fade(x0,y,x1,y,'#fff',o);
// a seam cut into one piece: dark, with light on its right edge
const seam=(x,y0,y1)=>P(`M${x} ${y0}V${y1}`,lgU(0,y0,0,y1,[[0,'#000',.5],[.75,'#000',.42],[1,'#000',0]]),1.4)+P(`M${x+1.2} ${y0}V${y1}`,lgU(0,y0,0,y1,[[0,'#fff',.1],[.75,'#fff',.07],[1,'#fff',0]]),.9);
const soft=(cx,cy,rx,ry,c,a)=>`<g transform="translate(${cx} ${cy}) scale(1 ${n(ry/rx,3)})">${C(0,0,rx,rgU(0,0,rx,[[0,c,a],[.3,c,a*.72],[.6,c,a*.27],[.82,c,a*.06],[1,c,0]]))}</g>`;
const cut=(x,y,w,h,r,s)=>G(s,`clip-path="url(#${def(i=>`<clipPath id="${i}"><rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}"/></clipPath>`)})"`);

/** light: of the glows; threads: of a source to a filter; ink: how strong they are, from: at their beginning, under the display; lines: between the sections */
const flow=({light=1,threads=9,ink=1,from=.1,lines=0}={})=>{
 let s=face(6,48,1268,612,14,'#26242b','#19181d'),g='';
 [[325,190,OR,300,250],[703,190,PU,300,250],[1081,190,BL,300,250],[72,250,GR,170,170],[140,450,OR,230,150],[330,470,PU,250,150],[470,470,BL,170,130],[640,450,YE,260,130],[1060,450,CY,320,140],[765,620,IV,330,90]].forEach(([x,y,c,rx,ry],i)=>g+=soft(x,y,rx,ry,c,light*(i<4?.2:i<7?.12:.075)));
 // a source's threads leave the whole width of its display and gather at the button of the filter that takes it
 const run=(x0,x1,y0,tx,ty,c,N,a)=>{for(let i=0;i<N;i++){const t=i/(N-1),x=lerp(x0,x1,t),e=tx+(t-.5)*16,m=ty-y0;g+=P(`M${n(x)} ${y0}C${n(x)} ${n(y0+m*.62)} ${n(e)} ${n(y0+m*.45)} ${n(e)} ${ty}`,lgU(0,y0,0,ty,from?[[0,c,from],[.45,c,a*.75],[1,c,a]]:[[0,c,0],[.22,c,a*.1],[.46,c,a*.85],[1,c,a]]),1)}};
 const few=Math.max(3,Math.round(threads*.78));
 run(160,470,221,38,458,OR,threads,.5*ink);run(560,860,221,76,458,PU,few,.42*ink);run(560,860,221,329,458,PU,few,.42*ink);run(930,1220,221,367,458,BL,threads,.5*ink);run(28,118,270,406,458,GR,Math.max(3,threads-3),.42*ink);
 s+=cut(6,48,1268,612,14,g);
 if(lines)s+=edges(lines);
 return s};

const edges=(o=1)=>[[135,60,300],[513,60,300],[891,60,300],[261,372,540],[513,372,540],[849,356,540],[513,566,650],[1017,566,650]].map(([x,a,b])=>down(x,a,b,.15*o)).join('')+across(551,16,1264,.13*o)+across(173,18,128,.13*o);
const LIVE='<!--live-->';     // here the picture is cut in two: silk.js draws between the halves

const rim=()=>R(6.5,48.5,1267,611,13.5,'none',`stroke="${lgU(0,48,0,660,[[0,'#8a8794',.4],[.3,'#6a6773',.18],[1,'#55525c',.14]])}"`);
const looks={
 // 1. no panels at all: one sheet, thin lines that fade out where the sections meet
 surface:{title:'1  One surface',card:none,bar:none,behind:()=>face(6,48,1268,612,14)+
  [[135,60,326],[513,60,326],[891,60,326],[261,356,540],[513,356,540],[849,356,540],[513,566,650],[1017,566,650]].map(([x,a,b])=>down(x,a,b)).join('')+across(339,16,1264)+across(551,16,1264)+across(173,18,128)},
 // 2. three trays, one per step of the sound; the sections in a tray share its title bar and are only parted by a seam
 trays:{title:'2  Three trays',card:none,bar:none,behind:()=>[[48,289,[135,513,891]],[341,208,[261,513,849]],[553,107,[513,1017]]].map(([y,h,xs],i)=>face(8,y,1264,h,12)+(i<2?F(`M8 ${y+30}V${y+12}A12 12 0 0 1 20 ${y}H1260A12 12 0 0 1 1272 ${y+12}V${y+30}Z`,'#fff','opacity=".04"')+P(`M9 ${y+30.5}H1271`,'#000',1,'opacity=".32"'):'')+xs.map(x=>seam(x,y+1,y+h-1)).join('')).join('')+across(173,18,128)},
 // 3. one sheet, lit by its sources; threads of their colour run to the filters they go to
 flow:{title:'3  Flowing colour',card:none,bar:none,behind:()=>flow()},
 // the two together: the sheet and its fading lines, with less light and fewer, fainter threads that only show between the rows
 quiet:{title:'5  One surface, colour a bit quieter',card:none,bar:none,behind:()=>flow({light:.62,threads:6,ink:.66,from:0,lines:.8})},
 hush:{title:'6  One surface, colour quieter still',card:none,bar:none,behind:()=>flow({light:.4,threads:4,ink:.45,from:0,lines:1})},
 // the threads become veils that move, see silk.js
 silk:{title:'7  Silk',card:none,bar:none,behind:()=>face(6,48,1268,612,14,'#26242b','#19181d')+LIVE+rim()+edges(1)},
 silkchord:{view:'chord',title:'8  Silk, Chord',bar:none,
  // the pads stay things to press: a quiet face without edge or shadow; the one that plays glows in its colour
  card:(x,y,w,h,o={})=>w!==151.5?'':R(x,y,w,h,9,lgU(0,y,0,y+h,[[0,'#2a2930'],[1,'#1f1e23']]))+(o.c?R(x,y,w,h,9,lgU(0,y,0,y+h,[[0,o.c,.07],[1,o.c,.22]]))+P(`M${x+14} ${y+h-.7}H${x+w-14}`,o.c,1.4,'opacity=".8" stroke-linecap="round"'):''),
  behind:()=>face(6,48,1268,612,14,'#26242b','#19181d')+LIVE+rim()+across(270.5,16,156)+across(270.5,1124,1264)+down(166,64,536)+down(1114,64,536)+across(554,16,1264)},
 silkblend:{view:'blend',title:'9  Silk, Blend',card:none,bar:none,melt:1,
  behind:()=>face(6,48,1268,612,14,'#26242b','#19181d')+LIVE+rim()+[1,2,3].map(j=>across(47+151.5*j,952,1264)).join('')+down(945,556,650)},
 // 4. the displays of a row are one long window; all controls stand on the sheet under it
 horizon:{title:'4  Long windows',card:none,bar:none,display:none,behind(){
  const pane=(x,y,w,h,xs)=>R(x,y,w,h,0,'#0d0c0f')+P(`M${x} ${y+.5}H${x+w}`,'#000',1,'opacity=".6"')+P(`M${x} ${y+h-.5}H${x+w}`,'#fff',1,'opacity=".08"')+xs.map(u=>fade(u,y+4,u,y+h-4,'#fff',.2)).join('');
  return face(6,48,1268,612,14)+pane(136,106,1137,114,[513,891])+down(135.5,60,326,.12)+across(173,18,128)+pane(7,374,1266,107,[261,513,849])+across(551,16,1264)+down(513,566,650)+down(1017,566,650)},
  // light on the glass: over the pictures, whose own ground would cut it off
  front:()=>G(cut(136,107,1137,112,0,[[325,OR],[703,PU],[1081,BL]].map(([x,c])=>soft(x,215,230,95,c,.2)).join(''))+cut(7,375,1266,105,0,[[136,476,IV,130,.07],[388,476,IV,130,.07],[681,470,YE,190,.1],[1010,470,CY,180,.1]].map(([x,y,c,r,a])=>soft(x,y,r,80,c,a)).join('')),'style="mix-blend-mode: screen"')}
};
const here=path.dirname(fileURLToPath(import.meta.url)),out=process.env.OUT||path.join(here,'out'),fonts=path.resolve(here,'../../../../st-shell/resources/fonts');fs.mkdirSync(out+'/project',{recursive:true});
const ff=[['Regular',400],['Medium',500],['SemiBold',600],['Bold',700]].map(([f,w])=>`@font-face{font-family:Inter;font-weight:${w};src:url("file://${fonts}/Inter-${f}.ttf")}`).join('');
const names=(process.env.ONLY||Object.keys(looks)+',cards').split(',').map(s=>s.trim()),boards={},order=[];
const silk=fs.readFileSync(path.join(here,'silk.js'),'utf8'),canvas='position: absolute; left: 6px; top: 48px; width: 1268px; height: 612px; border-radius: 14px; pointer-events: none';
const logic=(live,view)=>live?`${silk}
class Component extends DCLogic {
stage = el => { this.el = el; }
componentDidMount() {
if (!this.el) return;
const draw = silk(this.el, Math.min(2, window.devicePixelRatio || 1), '${view}'), still = matchMedia('(prefers-reduced-motion: reduce)'), t0 = performance.now();
const paint = now => draw(((now - t0) / 1000) % 16, this.props.strength ?? 1, still.matches ? 0 : this.props.movement ?? 1);
const step = now => { paint(now); this.next = still.matches ? 0 : requestAnimationFrame(step); };
this.turn = () => { cancelAnimationFrame(this.next); step(performance.now()); };
this.still = still; still.addEventListener('change', this.turn); step(t0);
}
componentDidUpdate() { if (this.still && this.still.matches) this.turn(); }
componentWillUnmount() { cancelAnimationFrame(this.next); if (this.still) this.still.removeEventListener('change', this.turn); }
renderVals() {
return { stage: this.stage };
}
}`:'class Component extends DCLogic {\nrenderVals() {\nreturn {};\n}\n}';
const tweaks={strength:{editor:'range',default:1,min:0,max:2,step:.05,section:'Silk'},movement:{editor:'range',default:1,min:0,max:2,step:.05,section:'Silk'}};
names.forEach((id,i)=>{Object.assign(look,plain,looks[id]||{});k.reset('c'+i+'_');look.melt=0;Object.assign(look,looks[id]||{});const view=(looks[id]||{}).view||'home',whole=v[view](),t=(looks[id]||{title:'Now: separate cards'}).title,bad=whole.match(/.{60}(NaN|undefined).{20}/);if(bad)console.log('BAD VALUE in',id,bad[0]);
 const live=whole.includes(LIVE),[a,b]=whole.split(LIVE),over='position: absolute; left: 0; top: 0',head=a.slice(0,a.indexOf('>')+1);
 const s=live?`${a}</svg><canvas @@ aria-hidden="true" style="${canvas}"></canvas>${head.replace('style="','style="'+over+'; ')}${b}`:whole;
 fs.writeFileSync(`${out}/${id}.html`,`<!doctype html><meta charset=utf-8><style>${ff}body{margin:0;background:#000}</style><div style="position: relative; width: ${W}px; height: ${H}px">${s.replace('@@','id="stage"')}</div>${live?`<script>${silk}
window.draw=silk(document.getElementById('stage'),2,'${view}');draw(+(new URLSearchParams(location.search).get('t')||3),1,1)</script>`:''}`);
 const x=s.replace('@@','ref="{{ stage }}"').replace(/<(stop|rect|circle|path|ellipse)([^<>]*?)\/>/g,'<$1$2></$1>'),file=i?id[0].toUpperCase()+id.slice(1):'Main';
 fs.writeFileSync(`${out}/project/${file}.dc.html`,`<!doctype html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>ST Synth: ${t}</title>\n<script src="./support.js"></script>\n</head>\n<body>\n<x-dc>\n<helmet>\n<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600;700&display=swap">\n<style>\nbody{margin:0}\n</style>\n</helmet>\n<div style="position: relative; width: ${W}px; height: ${H}px; overflow: hidden; background: #100f12">${x}</div>\n</x-dc>\n<script type="text/x-dc" data-dc-script data-props='${JSON.stringify({...(live?tweaks:{}),$preview:{width:W,height:H}})}'>\n${logic(live,view)}\n</script>\n</body>\n</html>\n`);
 boards[file+'.dc.html']={x:(i%2)*(W+80),y:Math.floor(i/2)*(H+120),w:W,h:H,title:t};order.push(file+'.dc.html');console.log(id,Math.round(x.length/1024)+'KB')});
fs.writeFileSync(out+'/project/canvas.json',JSON.stringify({v:3,createdOnFiles:{v:1,at:new Date().toISOString()},title:'ST Synth: connected layouts',launch:{view:'canvas'},pages:[],boards,order,notes:{},designSystems:[]}));
