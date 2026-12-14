const {test}=require('node:test'),assert=require('node:assert/strict');
const B=require('./boids.js'),standard=require('../boids-config.json');
const ballistic={...standard,count:2,min_speed:0,max_speed:40,separation_weight:0,alignment_weight:0,cohesion_weight:0,attractor_weight:0,swirl_weight:0};
test('flock is deterministic, bounded, finite, and moves for many steps',()=>{
  B.configure(standard);const a=B.create(),b=B.create(),before=JSON.stringify(a.birds);
  for(let n=0;n<1000;n++){B.step(a);B.step(b);for(const bird of a.birds){assert.ok(bird.x>=0&&bird.x<64&&bird.y>=0&&bird.y<64);assert.ok(Math.hypot(bird.vx,bird.vy)>=standard.min_speed-1e-8);assert.ok(Math.hypot(bird.vx,bird.vy)<=standard.max_speed+1e-8);}}
  assert.deepEqual(a,b);assert.notEqual(JSON.stringify(a.birds),before);
});
test('separation, alignment and cohesion act across the wrapping seam',()=>{
  function pair(change){B.configure({...ballistic,...change});const s=B.create();Object.assign(s.birds[0],{x:63,y:32,vx:0,vy:0});Object.assign(s.birds[1],{x:1,y:32,vx:0,vy:0});return s;}
  let s=pair({separation_weight:1});B.step(s);assert.ok(s.birds[0].vx<0&&s.birds[1].vx>0);
  s=pair({cohesion_weight:1});B.step(s);assert.ok(s.birds[0].vx>0&&s.birds[1].vx<0);
  s=pair({alignment_weight:1});s.birds[1].vy=5;B.step(s);assert.ok(s.birds[0].vy>0);assert.equal(B.delta(-62),2);
});
test('one bird and zero behaviors stay ballistic; coincident birds separate safely',()=>{
  B.configure({...ballistic,count:1});const s=B.create(),{vx,vy}=s.birds[0];for(let n=0;n<100;n++)B.step(s);assert.equal(s.birds[0].vx,vx);assert.equal(s.birds[0].vy,vy);
  B.configure({...ballistic,separation_weight:1});const overlap=B.create();Object.assign(overlap.birds[0],{x:20,y:20,vx:0,vy:0});Object.assign(overlap.birds[1],{x:20,y:20,vx:0,vy:0});B.step(overlap);assert.ok(overlap.birds[0].vx<0&&overlap.birds[1].vx>0);
});
test('catchup work is bounded; rewind resets; colors and trail-free rendering work',()=>{
  B.configure({...standard,trail_length:0,wing_span:0});const s=B.create();B.advance(s,3600000);assert.ok(s.seconds<=8*standard.update_ms/1000+1e-9);B.advance(s,0);assert.equal(s.seconds,0);
  const w={w:64,h:64},first=B.raster(w,0);for(let n=1;n<=20;n++)B.raster(w,n*.033);assert.notDeepEqual(B.raster(w,.66),first);B.reset(w);assert.deepEqual(B.raster(w,0),first);
  for(const mode of ['solid','gradient','rainbow']){B.configure({...standard,color_mode:mode});const c=B.color(4,0),later=B.color(4,4);if(mode==='solid')assert.deepEqual(c,later);else assert.notDeepEqual(c,later);assert.ok(c.every(n=>n>=0&&n<=255));assert.equal(B.raster({w:9,h:7},0).length,9*7*4);}
});
test('configuration rejects invalid numbers, ranges and colors',()=>{
  for(const change of [{count:0},{count:97},{count:1.5},{count:true},{max_speed:NaN},{max_force:Infinity},{min_speed:20,max_speed:10},{separation_radius:20,neighbor_radius:10},{color_mode:'party'},{color:'red'},{trail_length:17},{color_cycle_seconds:-1},{seed:4294967296}])assert.throws(()=>B.configure({...standard,...change}));B.configure(standard);
});
