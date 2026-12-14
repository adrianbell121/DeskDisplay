const {test}=require('node:test'),assert=require('node:assert/strict');
const F=require('./fun-faces.js'),base=require('../fun-faces-config.json');
const clone=()=>JSON.parse(JSON.stringify(base)),widget=type=>({type,w:64,h:64});

test('the four faces are distinct, opaque, deterministic and animated',()=>{
  F.configure(base);const images=[];
  for(const kind of F.kinds){
    const a=F.raster(widget(kind),2),b=F.raster(widget(kind),3);
    assert.equal(a.length,64*64*4);assert.deepEqual(a,F.raster(widget(kind),2));assert.notDeepEqual(a,b);
    assert.ok(a.every((v,i)=>i%4!==3||v===255));assert.ok(new Set(Array.from(a).filter((v,i)=>i%4!==3)).size>8);
    for(const old of images)assert.notDeepEqual(a,old);images.push(a);
  }
});
test('zero speed freezes motion and colors; palette changes take effect',()=>{
  const config=clone();for(const kind of F.kinds)config[kind].speed=0;F.configure(config);
  for(const kind of F.kinds)assert.deepEqual(F.raster(widget(kind),0),F.raster(widget(kind),100));
  const before=F.raster(widget('jellyfish'),0);config.jellyfish.color='#00ff00';config.jellyfish.secondary='#0000ff';F.configure(config);
  assert.notDeepEqual(before,F.raster(widget('jellyfish'),0));F.configure(base);
});
test('bounds and disabled optional effects remain valid at tiny sizes and large times',()=>{
  const config=clone();config.jellyfish.bubbles=0;config.jellyfish.sway=0;config.warp.trail=0;config.warp.twist=-2;config.fireworks.trail=0;config.fireworks.gravity=0;
  for(const kind of F.kinds)config[kind].cycle_seconds=0;F.configure(config);
  for(const kind of F.kinds)for(const [w,h]of [[1,1],[3,57],[64,64]])for(const seconds of [-1,0,20,86400]){const a=F.raster({type:kind,w,h},seconds);assert.equal(a.length,w*h*4);assert.ok(a.every((v,i)=>i%4!==3||v===255));}
  F.configure(base);
});
test('invalid configuration is rejected without replacing the working one',()=>{
  F.configure(base);const before=F.raster(widget('lava'),5);
  for(const [kind,key,value]of [['lava','count',1],['warp','count',129],['lava','size',NaN],['lava','speed',true],['lava','speed',Infinity],['jellyfish','tentacles',2.5],['fireworks','burst_seconds',0],['warp','twist',3],['jellyfish','color','pink']]){const c=clone();c[kind][key]=value;assert.throws(()=>F.configure(c));}
  for(const [kind,key]of [['lava','highlight'],['jellyfish','ink']]){const c=clone();c[kind][key]='white';assert.throws(()=>F.configure(c));}
  const missing=clone();delete missing.warp.spread;assert.throws(()=>F.configure(missing));
  const extra=clone();extra.lava.typo=2;assert.throws(()=>F.configure(extra));assert.throws(()=>F.configure({}));
  assert.deepEqual(before,F.raster(widget('lava'),5));assert.throws(()=>F.raster({type:'warp',w:0,h:64},0));
});
