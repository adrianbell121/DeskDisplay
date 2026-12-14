(function(){
'use strict';
const commonJS=typeof module!=='undefined'&&module.exports;
const C=commonJS?require('./cellular-automata.js'):window.CellularAutomata;
const width=64,height=27,top=18;
const inClock=(x,y)=>x>=7&&x<56&&y>=7&&y<20;
const borderLabels={
 time_border_inner_gap:'Inner blank gap (px)',
 time_border_width:'Border width (px)',
 time_border_outer_gap:'Outer blank gap (px)',
 time_border_chamfer:'Corner chamfer (px)',
};

function paintStroke(settings,from,to,brush){
 const pattern=settings.time_border_pixels;
 let pixels;
 let {x,y}=from;
 const dx=Math.abs(to.x-x),dy=-Math.abs(to.y-y),stepX=Math.sign(to.x-x),stepY=Math.sign(to.y-y);
 let error=dx+dy;
 for(;;){
  if(!inClock(x,y)){
   pixels??=pattern?pattern.split(''):Array.from({length:width*height},(_,i)=>{
    const column=i%width,row=Math.floor(i/width);
    return inClock(column,row)?'0':String(C.borderPixel(column,row+top,settings));
   });
   pixels[y*width+x]=brush;
  }
  if(x===to.x&&y===to.y)break;
  const doubled=2*error;
  if(doubled>=dy){error+=dy;x+=stepX;}
  if(doubled<=dx){error+=dx;y+=stepY;}
 }
 return pixels?pixels.join(''):pattern;
}

function validate(config,fields){
 for(const f of fields){const g=config?.[f.group],v=f.section?g?.[f.section]?.[f.key]:g?.[f.key];
  const valid=f.kind==='pixels'?C.validBorderPixels(v):f.kind==='color'?typeof v==='string'&&/^#[0-9a-f]{6}$/i.test(v):f.kind==='enum'?f.choices.includes(v):typeof v==='number'&&Number.isFinite(v)&&v>=f.min&&v<=f.max&&(f.kind!=='integer'||Number.isInteger(v));
  if(!valid)throw new Error('Invalid setting: '+f.key);
 }
 const c=config?.cellular;
 if(c&&c.time_border_inner_gap+c.time_border_width+c.time_border_outer_gap>7)throw new Error('The inner gap, border width and outer gap must total 7 pixels or less.');
 return config;
}
function openConfig(raw,current,group,fields){
 let config=raw.config||raw;
 if(!config.cellular&&!config.boids&&!config.fun){
  const values=Object.fromEntries(Object.entries(config).filter(([key])=>key!=='_comments'));config=JSON.parse(JSON.stringify(current));
  if(['cellular','boids'].includes(group))config[group]=values;
  else if(values.lava&&values.warp)config.fun=values;
  else config.fun[group]=values;
 }
 const defaults=Object.fromEntries(fields.filter(f=>f.group==='cellular'&&Object.hasOwn(f,'default')).map(f=>[f.key,f.default]));
 if(config.cellular&&Object.keys(defaults).length)config={...config,cellular:{...defaults,...config.cellular}};
 if(config.cellular&&Object.hasOwn(config.cellular,'time_border_color')){
  const cellular={...config.cellular};delete cellular.time_border_color;config={...config,cellular};
 }
 return validate(config,fields);
}
if(commonJS){module.exports={validate,openConfig,paintStroke};return;}
if(!window.BoardWorkspace)return;
const B=window.BoardWorkspace,panel=document.createElement('section');panel.className='weather-scene-panel';panel.id='animation-settings';
panel.innerHTML=`<details open>
 <summary>Animation settings · saved on this board</summary>
 <p>Settings apply to all faces using that animation. Save updates the board immediately.</p>
 <label>Animation <select id="animation-group"><option value="cellular">Cellular automata / Reverse Life clock</option><option value="boids">Neon Flock</option><option value="lava">Lava Lounge</option><option value="warp">Warp Drive</option><option value="jellyfish">Jellyfish Disco</option><option value="fireworks">Firework Party</option></select></label>
 <div id="animation-fields" class="animation-fields"></div>
 <section id="clock-border-editor" hidden>
  <h3>Clock overlay border</h3>
  <p>The border forms with the clock, uses its gradient, and joins the game when the hold ends.</p>
  <div id="clock-border-fields" class="animation-fields"></div>
  <div id="clock-border-tools">
   <button type="button" data-brush="2" aria-pressed="true">Live cell</button>
   <button type="button" data-brush="1" aria-pressed="false">Blank</button>
   <button type="button" data-brush="0" aria-pressed="false">Reveal game</button>
   <button type="button" id="clock-border-clear">Clear border</button>
   <button type="button" id="clock-border-auto">Use automatic border</button>
  </div>
  <p id="clock-border-mode"></p>
  <canvas id="clock-border-grid" width="640" height="270" tabindex="0" aria-label="Clock border pixel grid" aria-describedby="clock-border-instructions"></canvas>
  <p id="clock-border-instructions">Drag around the sample clock to paint. Use arrow keys to move and Space or Enter to paint. The clock area is locked.</p>
  <output id="clock-border-position" class="sr-only" aria-live="polite"></output>
 </section>
 <button id="animation-save">Save to board</button> <button id="animation-reload">Open saved settings</button> <button id="animation-import">Open JSON file</button> <button id="animation-export">Save JSON file</button>
 <input id="animation-file" type="file" accept=".json,application/json" hidden><p id="animation-status" role="status"></p>
</details>`;
document.querySelector('.studio-workspace').before(panel);
const $=id=>panel.querySelector('#'+id),inputs=new Map();let data=null,busy=false,dirty=false;
const editor=$('clock-border-editor'),grid=$('clock-border-grid'),ctx=grid.getContext('2d');
const sampleClock=C.clockCells(new Date(2020,0,1,12,34));
const brushButtons=[...editor.querySelectorAll('[data-brush]')];
let brush='2',cursor={x:7,y:4},stroke=null;
function changed(){dirty=true;$('animation-status').textContent='Unsaved changes';}

function drawBorder(){
 if(editor.hidden)return;
 const settings=data.config.cellular;
 for(let y=0;y<height;y++)for(let x=0;x<width;x++){
  const pixel=C.borderPixel(x,y+top,settings);
  const game=(x*x*3+y*y*7+x*y)%41<9?'#34513d':'#15231b';
  if(sampleClock[(y+top)*width+x]||pixel===2){
   const [r,g,b]=C.cellColor(x,y+top,0,settings);
   ctx.fillStyle=`rgb(${r}, ${g}, ${b})`;
  }else ctx.fillStyle=pixel===1?'#000000':game;
  ctx.fillRect(x*10,y*10,10,10);
 }
 ctx.strokeStyle='#ffffff18';ctx.lineWidth=1;ctx.beginPath();
 for(let x=1;x<width;x++){ctx.moveTo(x*10-.5,0);ctx.lineTo(x*10-.5,grid.height);}
 for(let y=1;y<height;y++){ctx.moveTo(0,y*10-.5);ctx.lineTo(grid.width,y*10-.5);}
 ctx.stroke();
 if(document.activeElement===grid){ctx.strokeStyle='#ffffff';ctx.lineWidth=2;ctx.strokeRect(cursor.x*10+1,cursor.y*10+1,8,8);}
 const custom=!!settings.time_border_pixels;
 $('clock-border-mode').textContent=custom?'Painted border. Spacing and chamfer apply to the automatic border.':'Automatic border. Painting starts from this design.';
 $('clock-border-auto').disabled=!custom;
 editor.style.setProperty('--clock-border-ink',settings.color);
}
function setPattern(pattern){
 const settings=data.config.cellular;
 if(pattern!==settings.time_border_pixels){settings.time_border_pixels=pattern;changed();}
 drawBorder();
}
for(const button of brushButtons)button.onclick=()=>{
 brush=button.dataset.brush;
 for(const option of brushButtons)option.setAttribute('aria-pressed',String(option===button));
};
$('clock-border-clear').onclick=()=>setPattern('0'.repeat(width*height));
$('clock-border-auto').onclick=()=>setPattern('');
function point(e){
 const rect=grid.getBoundingClientRect(),x=Math.floor((e.clientX-rect.left)*width/rect.width),y=Math.floor((e.clientY-rect.top)*height/rect.height);
 return x>=0&&x<width&&y>=0&&y<height?{x,y}:null;
}
grid.onpointerdown=e=>{
 if(e.button!==0||stroke)return;
 const next=point(e);if(!next)return;
 grid.setPointerCapture(e.pointerId);grid.focus({preventScroll:true});
 stroke={id:e.pointerId,last:next};cursor=next;
 setPattern(paintStroke(data.config.cellular,next,next,brush));
};
grid.onpointermove=e=>{
 if(e.pointerId!==stroke?.id)return;
 const next=point(e),last=stroke.last;stroke.last=next;
 if(!next||last?.x===next.x&&last?.y===next.y)return;
 cursor=next;setPattern(paintStroke(data.config.cellular,last||next,next,brush));
};
grid.onpointerup=grid.onpointermove;
grid.onlostpointercapture=()=>{stroke=null;};
grid.onfocus=grid.onblur=drawBorder;
grid.onkeydown=e=>{
 const directions={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]};
 if(e.key===' '||e.key==='Enter'){
  e.preventDefault();setPattern(paintStroke(data.config.cellular,cursor,cursor,brush));
 }else if(directions[e.key]){
  e.preventDefault();const [dx,dy]=directions[e.key];
  cursor={x:Math.min(width-1,Math.max(0,cursor.x+dx)),y:Math.min(height-1,Math.max(0,cursor.y+dy))};
  drawBorder();
 }else return;
 const pixel=C.borderPixel(cursor.x,cursor.y+top,data.config.cellular);
 $('clock-border-position').textContent=`Column ${cursor.x+1}, row ${cursor.y+1}. ${inClock(cursor.x,cursor.y)?'Clock area':['Game','Blank','Live cell'][pixel]}.`;
};
function section(f){return f.group==='fun'?f.section:f.group;}
function value(f){return f.section?data.config[f.group][f.section]:data.config[f.group];}
function render(){
 const fields=$('animation-fields'),borderFields=$('clock-border-fields');
 fields.replaceChildren();borderFields.replaceChildren();inputs.clear();
 const selected=data?.fields.filter(f=>section(f)===$('animation-group').value)||[];
 editor.hidden=!selected.some(f=>f.kind==='pixels');
 for(const f of selected){
  if(f.kind==='pixels')continue;
  const name=borderLabels[f.key]||f.key.replaceAll('_',' '),isBorder=!!borderLabels[f.key];
  const label=document.createElement('label'),input=document.createElement(f.kind==='enum'?'select':'input');label.textContent=name;
  if(f.kind==='enum')for(const choice of f.choices)input.add(new Option(choice,choice));
  else{input.required=true;input.type=f.kind==='color'?'color':'number';if(f.kind!=='color'){input.min=f.min;input.max=f.max;input.step=f.kind==='integer'?'1':'any';}}
  input.value=f.kind==='number'?Number(Number(value(f)[f.key]).toPrecision(7)):value(f)[f.key];input.setAttribute('aria-label',name);
  input.oninput=()=>{value(f)[f.key]=input.type==='number'?input.valueAsNumber:input.value;changed();if(isBorder||['color','gradient','gradient_end_color'].includes(f.key))drawBorder();};
  label.append(input);const hint=document.createElement('small');hint.textContent=f.help||(['integer','number'].includes(f.kind)?`${f.min}–${f.max}`:'');label.append(hint);(isBorder?borderFields:fields).append(label);inputs.set(f.key,input);
 }
 drawBorder();
}
function preview(){window.CellularAutomata.configure(data.config.cellular);window.Boids.configure(data.config.boids);window.FunFaces.configure(data.config.fun);window.Studio.paint();}
async function load(){data=await B.get('/api/animation-config');dirty=false;preview();render();$('animation-status').textContent='Opened saved board settings';}
$('animation-group').onchange=render;
$('animation-save').onclick=async()=>{
 if(busy||!data)return;
 for(const input of inputs.values())if(!input.reportValidity())return;
 try{validate(data.config,data.fields);}catch(e){$('animation-status').textContent=e.message;return;}
 busy=true;panel.inert=true;$('animation-save').disabled=true;
 try{
  await B.beginMenu();data=await B.post('/api/animation-config',{revision:data.revision,config:data.config});
  dirty=false;preview();render();$('animation-status').textContent='Saved on board · animation updated';
 }catch(e){$('animation-status').textContent=e.message+' Open saved settings to reload before retrying.';}
 finally{B.endMenu();busy=false;panel.inert=false;$('animation-save').disabled=false;}
};
$('animation-reload').onclick=()=>{if(!busy)load().catch(e=>$('animation-status').textContent=e.message);};
$('animation-import').onclick=()=>$('animation-file').click();
$('animation-file').onchange=async e=>{try{const file=e.target.files[0];if(!file)return;if(file.size>16384)throw new Error('Use a JSON file under 16 KB.');const raw=JSON.parse(await file.text());data.config=openConfig(raw,data.config,$('animation-group').value,data.fields);dirty=true;render();$('animation-status').textContent='JSON opened · review and Save to board to apply';}catch(e){$('animation-status').textContent=e.message;}finally{e.target.value='';}};
$('animation-export').onclick=()=>{if(data)window.Studio.download(new Blob([JSON.stringify(data.config,null,2)],{type:'application/json'}),'animation-config.json');};
window.BoardAnimationConfig={select(mode,scroll=false){const group=['automata','reverse'].includes(mode)?'cellular':mode;if([...$('animation-group').options].some(o=>o.value===group)){$('animation-group').value=group;render();if(scroll)panel.scrollIntoView({behavior:'smooth',block:'start'});}}};
function chooseFace(){if(!data||dirty)return;const types=window.Studio.face.widgets.map(w=>w.type),group=types.includes('cellularAutomata')?'cellular':types.find(t=>['boids','lava','warp','jellyfish','fireworks'].includes(t));if(group&&group!==$('animation-group').value){$('animation-group').value=group;render();}}
window.addEventListener('studio:refresh',chooseFace);
load().then(chooseFace).catch(e=>$('animation-status').textContent=e.message);
})();
