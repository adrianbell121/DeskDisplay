(function(root){
  'use strict';
  const I=typeof module!=='undefined'&&module.exports?require('./island-assets.js'):root.IslandAssets;
  const borderDefaults=Object.freeze({
    time_border_inner_gap:2,time_border_width:1,time_border_outer_gap:1,
    time_border_chamfer:2,time_border_color:'#94e780',time_border_pixels:''
  });
  let config=typeof module!=='undefined'&&module.exports?require('../cellular-automata-config.json'):null;
  function validBorderPixels(value){
    return typeof value==='string'&&(value===''||value.length===64*27&&!/[^012]/.test(value));
  }
  function configure(value){
    value={...borderDefaults,...value};
    for(const [key,low,high]of [['time_reverse_frames',0,120],['update_ms',1,60000],['time_hold_seconds',0,59],['clear_every_minutes',1,60],['fade_after_seconds',0,86400],['fade_duration_seconds',1,86400],['switch_engine_spawn_seconds',0,86400]])if(!Number.isInteger(value[key])||value[key]<low||value[key]>high)throw new Error('Invalid cellular automata setting: '+key);
    if(value.time_reverse_frames*value.update_ms+value.time_hold_seconds*1000>60000)throw new Error('Time animation lead-in plus hold must fit within one minute');
    if(60%value.clear_every_minutes||!['none','horizontal','vertical','both'].includes(value.gradient)||!['color','gradient_end_color'].every(key=>/^#[0-9a-f]{6}$/i.test(value[key])))throw new Error('Invalid cellular automata clear interval or colors');
    const dimensions=['time_border_inner_gap','time_border_width','time_border_outer_gap','time_border_chamfer'];
    if(dimensions.some(key=>!Number.isInteger(value[key])||value[key]<0||value[key]>7)||
       value.time_border_inner_gap+value.time_border_width+value.time_border_outer_gap>7||
       typeof value.time_border_color!=='string'||!/^#[0-9a-f]{6}$/i.test(value.time_border_color)||
       !validBorderPixels(value.time_border_pixels))throw new Error('Invalid clock overlay border settings');
    config=value;
  }
  if(config)configure(config);
  const states=new WeakMap();
  function create(){return {cells:new Uint8Array(4096),born:new Float64Array(4096),minuteMs:-1,overlayAt:-1,pending:false,seconds:0,spawnedAt:null};}
  function clockContains(x,y){return x>=7&&x<=55&&y>=25&&y<=37;}
  function borderPixel(x,y,settings){
    if(clockContains(x,y))return 1;
    if(x<0||x>=64||y<18||y>44)return 0;
    const {time_border_pixels:pixels,time_border_inner_gap:inner,time_border_width:width,
      time_border_outer_gap:outer,time_border_chamfer:chamfer}=settings;
    if(pixels)return Number(pixels[(y-18)*64+x]);
    const dx=Math.max(7-x,x-55),dy=Math.max(25-y,y-37),edge=inner+width;
    const corner=Math.min(chamfer,edge);
    // One step in distance adds one pixel on both straight and 45° edges.
    const distance=corner?Math.max(dx,dy,dx+dy-(edge-corner)):Math.max(dx,dy);
    if(distance<=inner)return 1;
    if(distance<=edge)return 2;
    return distance<=edge+outer?1:0;
  }
  function clockCells(date){
    const clock=I.raster({islandPart:0,w:49,h:13,color:'#ffffff',secondary:'#ffffff',format:'12',speed:1},0,date);
    const cells=new Uint8Array(4096);
    for(let y=0;y<13;y++)for(let x=0;x<49;x++)cells[(25+y)*64+7+x]=clock[(y*49+x)*4+3]?1:0;
    return cells;
  }
  function clockFrames(date){
    const frames=[clockCells(date)],state={cells:frames[0]};
    for(let i=1;i<=config.time_reverse_frames;i++){step(state);frames.push(state.cells);}
    return frames;
  }
  function merge(state,cells,seconds){
    for(let i=0;i<4096;i++)if(cells[i]){if(!state.cells[i])state.born[i]=seconds+1;state.cells[i]=1;}
  }
  function spawnSwitchEngine(state,x,y,orientation,seconds){
    const points=[[1,0],[3,0],[0,1],[1,2],[4,2],[3,3],[4,3],[5,3]];
    for(let [dx,dy]of points){
      if(orientation&4)dx=-dx;
      for(let turn=0;turn<(orientation&3);turn++)[dx,dy]=[-dy,dx];
      const i=((y+dy+64)%64)*64+(x+dx+64)%64;
      if(!state.cells[i])state.born[i]=seconds+1;state.cells[i]=1;
    }
  }
  function target(wall){
    const minute=Math.floor(wall/60000)*60000,phase=wall-minute;
    if(phase<config.time_hold_seconds*1000)return minute;
    if(config.time_reverse_frames&&60000-phase<=config.time_reverse_frames*config.update_ms)return minute+60000;
    return -1;
  }
  function overlay(state,date){
    if(!state.pending)return null;
    const index=Math.max(0,Math.min(config.time_reverse_frames,Math.ceil((state.overlayAt-date.getTime())/config.update_ms)));
    return state.frames[index];
  }
  function step(state){
    const next=new Uint8Array(4096),cells=state.cells;
    for(let y=0;y<64;y++)for(let x=0;x<64;x++){
      let neighbors=0;
      for(let dy=-1;dy<=1;dy++)for(let dx=-1;dx<=1;dx++)if(dx||dy)neighbors+=cells[((y+dy+64)%64)*64+(x+dx+64)%64];
      const i=y*64+x;next[i]=neighbors===3||cells[i]&&neighbors===2?1:0;
    }
    state.cells=next;
  }
  function reset(w){states.delete(w);}
  function age(state,seconds){
    for(let i=0;i<4096;i++){
      if(!state.cells[i]){state.born[i]=0;continue;}
      if(!state.born[i])state.born[i]=seconds+1;
      if(seconds+1-state.born[i]>=config.fade_after_seconds+config.fade_duration_seconds){state.cells[i]=0;state.born[i]=0;}
    }
  }
  function advance(state,seconds,date){
    if(state.spawnedAt===null)state.spawnedAt=seconds;
    age(state,seconds);
    const wall=date.getTime(),minute=Math.floor(wall/60000)*60000,initial=state.minuteMs<0,changed=state.minuteMs!==minute;
    if(changed){
      if(date.getMinutes()%config.clear_every_minutes===0){state.cells.fill(0);state.born.fill(0);}
      state.minuteMs=minute;
    }
    if(seconds-state.seconds>=config.update_ms/1000){step(state);state.seconds=seconds;}
    if(state.pending&&(Math.floor(state.overlayAt/60000)<minute/60000||Math.floor(state.overlayAt/60000)>minute/60000+1)){state.pending=false;state.overlayAt=-1;}
    if(state.pending&&wall>=state.overlayAt+config.time_hold_seconds*1000){merge(state,state.frames[0],seconds);state.pending=false;}
    let next=target(wall);
    if(next<0&&initial)next=wall;
    else if(next<0&&changed&&state.overlayAt!==minute)next=minute;
    if(next>=0&&next!==state.overlayAt){
      if(state.pending)merge(state,state.frames[0],seconds);
      state.frames=clockFrames(new Date(next));state.overlayAt=next;state.pending=true;
    }
    if(state.pending&&wall>=state.overlayAt+config.time_hold_seconds*1000){merge(state,state.frames[0],seconds);state.pending=false;}
    if(config.switch_engine_spawn_seconds&&seconds-state.spawnedAt>=config.switch_engine_spawn_seconds){
      spawnSwitchEngine(state,Math.floor(Math.random()*64),Math.floor(Math.random()*64),Math.floor(Math.random()*8),seconds);state.spawnedAt=seconds;
    }
    age(state,seconds);
  }
  function cellColor(x,y,ageSeconds){
    const p=config.gradient==='horizontal'?x/63:config.gradient==='vertical'?y/63:config.gradient==='both'?(x+y)/126:0;
    const a=parseInt(config.color.slice(1),16),b=parseInt(config.gradient_end_color.slice(1),16);
    const light=Math.max(0,Math.min(1,1-(ageSeconds-config.fade_after_seconds)/config.fade_duration_seconds));
    const rgb=[16,8,0].map(shift=>Math.floor(Math.floor(((a>>shift)&255)*(1-p)+((b>>shift)&255)*p)*light));
    return panelColor(rgb);
  }
  function panelColor([r,g,b]){return [Math.round((r>>3)*255/31),Math.round((g>>2)*255/63),Math.round((b>>3)*255/31),255];}
  function raster(w,seconds,date){
    let state=states.get(w);
    if(!state||seconds<state.seconds){state=create();state.seconds=seconds;states.set(w,state);}
    advance(state,seconds,date);
    const top=overlay(state,date);
    const borderRgb=parseInt(config.time_border_color.slice(1),16);
    const borderColor=panelColor([borderRgb>>16,(borderRgb>>8)&255,borderRgb&255]);
    const out=new Uint8ClampedArray(w.w*w.h*4);
    for(let y=0;y<w.h;y++)for(let x=0;x<w.w;x++){
      const sx=Math.floor((x+.5)*64/w.w),sy=Math.floor((y+.5)*64/w.h),i=sy*64+sx,offset=(y*w.w+x)*4;
      const shade=top?borderPixel(sx,sy,config):0;
      if(top?.[i]&&clockContains(sx,sy))out.set(cellColor(sx,sy,0),offset);
      else if(shade===2)out.set(borderColor,offset);
      else if(shade===1)out[offset+3]=255;
      else if(state.cells[i])out.set(cellColor(sx,sy,seconds+1-state.born[i]),offset);
    }
    return out;
  }
  const api={configure,create,clockCells,clockFrames,merge,spawnSwitchEngine,target,overlay,step,age,advance,cellColor,reset,raster,borderDefaults,borderPixel,validBorderPixels};if(typeof module!=='undefined'&&module.exports)module.exports=api;else root.CellularAutomata=api;
})(typeof globalThis!=='undefined'?globalThis:this);
