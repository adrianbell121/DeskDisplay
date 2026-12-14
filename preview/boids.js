(function(root){
  'use strict';
  const node=typeof module!=='undefined'&&module.exports;
  const ranges={count:[1,96,1],seed:[1,4294967295,1],update_ms:[16,100,1],min_speed:[0,40],max_speed:[.1,40],max_force:[0,80],neighbor_radius:[1,32],separation_radius:[0,32],separation_weight:[0,5],alignment_weight:[0,5],cohesion_weight:[0,5],attractor_weight:[0,5],swirl_weight:[-5,5],attractor_radius:[0,28],attractor_period_seconds:[1,300],trail_length:[0,16,1],trail_decay:[0,1],wing_span:[0,2,1],color_cycle_seconds:[0,300],brightness:[0,1]};
  const colors=['color','secondary_color','background_color'];
  let config,states=new WeakMap();
  function configure(value){
    if(!value||typeof value!=='object')throw new Error('Boids settings must be an object');
    for(const [key,[low,high,integer]]of Object.entries(ranges))if(!Number.isFinite(value[key])||value[key]<low||value[key]>high||integer&&!Number.isInteger(value[key]))throw new Error('Invalid boids setting: '+key);
    if(value.min_speed>value.max_speed||value.separation_radius>value.neighbor_radius)throw new Error('Boids minimum speed / separation radius exceeds its maximum');
    if(!['solid','gradient','rainbow'].includes(value.color_mode)||colors.some(key=>typeof value[key]!=='string'||!/^#[0-9a-f]{6}$/i.test(value[key])))throw new Error('Invalid boids colors');
    config=Object.fromEntries([...Object.keys(ranges),...colors,'color_mode'].map(key=>[key,value[key]]));states=new WeakMap();
  }
  if(node)configure(require('../boids-config.json'));
  const wrap=n=>n-Math.floor(n/64)*64,delta=n=>n-Math.floor((n+32)/64)*64;
  function limit(x,y,max){const length=Math.hypot(x,y);return length>max&&length>0?[x*max/length,y*max/length]:[x,y];}
  function create(milliseconds=0){
    let seed=config.seed;
    const random=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return (seed>>>8)/16777216;};
    const birds=Array.from({length:config.count},()=>{
      const x=random()*64,y=random()*64,angle=random()*Math.PI*2,speed=(config.min_speed+config.max_speed)/2;
      return {x,y,vx:Math.cos(angle)*speed,vy:Math.sin(angle)*speed,trail:Array.from({length:config.trail_length+1},()=>[x,y])};
    });
    return {birds,head:0,updated_ms:milliseconds,seconds:0};
  }
  function step(s){
    const c=config,dt=c.update_ms/1000,angle=(s.seconds/c.attractor_period_seconds%1)*Math.PI*2,tx=32+Math.cos(angle)*c.attractor_radius,ty=32+Math.sin(angle)*c.attractor_radius;
    const next=s.birds.map((b,i)=>{
      let sx=0,sy=0,ax=0,ay=0,cx=0,cy=0,neighbors=0;
      s.birds.forEach((other,j)=>{if(i===j)return;const dx=delta(other.x-b.x),dy=delta(other.y-b.y),d2=dx*dx+dy*dy;
        if(d2<c.neighbor_radius*c.neighbor_radius){neighbors++;ax+=other.vx;ay+=other.vy;cx+=dx;cy+=dy;
          if(d2<c.separation_radius*c.separation_radius){if(d2<.0001){sx+=i<j?-1:1;sy+=i<j?1:-1;}else{sx-=dx/d2;sy-=dy/d2;}}
        }
      });
      let dx=delta(tx-b.x),dy=delta(ty-b.y),distance=Math.hypot(dx,dy);if(distance>0){dx/=distance;dy/=distance;}
      let fx=sx*c.separation_weight*c.max_speed,fy=sy*c.separation_weight*c.max_speed;
      if(neighbors){fx+=(ax/neighbors-b.vx)*c.alignment_weight+cx/neighbors*c.cohesion_weight;fy+=(ay/neighbors-b.vy)*c.alignment_weight+cy/neighbors*c.cohesion_weight;}
      fx+=(dx*c.attractor_weight-dy*c.swirl_weight)*c.max_speed;fy+=(dy*c.attractor_weight+dx*c.swirl_weight)*c.max_speed;
      [fx,fy]=limit(fx,fy,c.max_force);
      let vx=b.vx+fx*dt,vy=b.vy+fy*dt,speed=Math.hypot(vx,vy);
      if(speed<c.min_speed){if(speed>.00001){vx*=c.min_speed/speed;vy*=c.min_speed/speed;}else{vx=c.min_speed;vy=0;}}
      return limit(vx,vy,c.max_speed);
    });
    s.head=(s.head+1)%(c.trail_length+1);
    s.birds.forEach((b,i)=>{[b.vx,b.vy]=next[i];b.x=wrap(b.x+b.vx*dt);b.y=wrap(b.y+b.vy*dt);b.trail[s.head]=[b.x,b.y];});s.seconds+=dt;
  }
  function advance(s,milliseconds){
    if(milliseconds<s.updated_ms)Object.assign(s,create(milliseconds));
    if(milliseconds-s.updated_ms>config.update_ms*8)s.updated_ms=milliseconds-config.update_ms*8;
    while(milliseconds-s.updated_ms>=config.update_ms){step(s);s.updated_ms+=config.update_ms;}
  }
  const rgb=hex=>[1,3,5].map(at=>parseInt(hex.slice(at,at+2),16));
  function color(i,seconds,light=1){
    let phase=i/config.count;if(config.color_cycle_seconds>0)phase+=seconds/config.color_cycle_seconds%1;phase-=Math.floor(phase);light*=config.brightness;
    if(config.color_mode==='rainbow')return [0,4,2].map(offset=>Math.min(1,Math.max(0,Math.abs((phase*6+offset)%6-3)-1))*255*light);
    const a=rgb(config.color),b=rgb(config.secondary_color),blend=config.color_mode==='gradient'?.5-.5*Math.cos(phase*Math.PI*2):0;
    return a.map((n,k)=>(n+(b[k]-n)*blend)*light);
  }
  function draw(s){
    const out=new Uint8ClampedArray(4096*4),background=rgb(config.background_color);
    const quantize=c=>[Math.round((Math.floor(c[0])>>3)*255/31),Math.round((Math.floor(c[1])>>2)*255/63),Math.round((Math.floor(c[2])>>3)*255/31),255];
    const bg=quantize(background);for(let i=0;i<4096;i++)out.set(bg,i*4);
    const dot=(x,y,c)=>out.set(quantize(c),(wrap(Math.floor(y+.5))*64+wrap(Math.floor(x+.5)))*4);
    for(let age=config.trail_length;age>=0;age--)s.birds.forEach((b,i)=>{const at=(s.head+config.trail_length+1-age)%(config.trail_length+1),light=Math.pow(config.trail_decay,age);if(light>0)dot(...b.trail[at],color(i,s.seconds,light));});
    s.birds.forEach((b,i)=>{const speed=Math.hypot(b.vx,b.vy),dx=speed>.00001?b.vx/speed:1,dy=speed>.00001?b.vy/speed:0,c=color(i,s.seconds,.7);
      for(let wing=1;wing<=config.wing_span;wing++){dot(b.x-dx*wing+dy*wing,b.y-dy*wing-dx*wing,c);dot(b.x-dx*wing-dy*wing,b.y-dy*wing+dx*wing,c);}dot(b.x,b.y,color(i,s.seconds));
    });return out;
  }
  function reset(w){states.delete(w);}
  function raster(w,seconds){
    if(!config)throw new Error('Load boids-config.json before rendering Neon Flock');
    if(!Number.isFinite(seconds)||seconds<0)seconds=0;
    let s=states.get(w);if(!s){s=create(seconds*1000);states.set(w,s);}advance(s,seconds*1000);
    const native=draw(s),out=new Uint8ClampedArray(w.w*w.h*4);
    for(let y=0;y<w.h;y++)for(let x=0;x<w.w;x++){const sx=Math.floor((x+.5)*64/w.w),sy=Math.floor((y+.5)*64/w.h);out.set(native.subarray((sy*64+sx)*4,(sy*64+sx)*4+4),(y*w.w+x)*4);}return out;
  }
  const api={configure,create,step,advance,draw,color,reset,raster,delta};if(node)module.exports=api;else root.Boids=api;
})(typeof globalThis!=='undefined'?globalThis:this);
