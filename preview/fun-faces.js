(function(root){
  'use strict';
  const node=typeof module!=='undefined'&&module.exports,TAU=Math.PI*2;
  const kinds=['lava','warp','jellyfish','fireworks'];
  const common={speed:[0,4],cycle_seconds:[0,300]};
  const fields={
    lava:{count:[2,8,true],size:[4,14],wobble:[0,16],threshold:[.5,4]},
    warp:{count:[8,128,true],spread:[12,48],trail:[0,8],twist:[-2,2]},
    jellyfish:{count:[1,6,true],size:[3,9],tentacles:[2,6,true],tentacle_length:[4,22,true],sway:[0,6],bubbles:[0,32,true]},
    fireworks:{count:[1,5,true],particles:[8,48,true],burst_seconds:[1.5,8],size:[8,32],gravity:[0,20],trail:[0,5,true]}
  };
  let config;
  function configure(raw){
    if(!raw||typeof raw!=='object'||Array.isArray(raw)||Object.keys(raw).some(k=>!kinds.includes(k)&&k!=='_comments'))throw new Error('Invalid fun face configuration');
    const result={};
    for(const kind of kinds){
      const value=raw[kind],numbers={...common,...fields[kind]},colors=['background','color','secondary','highlight',...(kind==='jellyfish'?['ink']:[])],keys=[...Object.keys(numbers),...colors];
      if(!value||typeof value!=='object'||Array.isArray(value)||Object.keys(value).length!==keys.length||Object.keys(value).some(k=>!keys.includes(k)))throw new Error('Missing or unknown fun face setting: '+kind);
      for(const [key,[low,high,integer]]of Object.entries(numbers))if(typeof value[key]!=='number'||!Number.isFinite(value[key])||value[key]<low||value[key]>high||integer&&!Number.isInteger(value[key]))throw new Error('Invalid fun face setting: '+kind+'.'+key);
      for(const key of colors)if(typeof value[key]!=='string'||!/^#[0-9a-f]{6}$/i.test(value[key]))throw new Error('Invalid fun face color: '+kind+'.'+key);
      result[kind]={...value};
      for(const key of colors)result[kind][key]=parseInt(value[key].slice(1),16);
    }
    config=result;
  }
  if(node)configure(require('../fun-faces-config.json'));
  const fract=n=>n-Math.floor(n),clamp=n=>Math.max(0,Math.min(1,n));
  function hash(n){n=n>>>0;n=Math.imul(n^(n>>>16),0x7feb352d);n=Math.imul(n^(n>>>15),0x846ca68b);n=(n^(n>>>16))>>>0;return (n&65535)/65535;}
  function mix(a,b,f){f=clamp(f);let result=0;for(let shift=0;shift<=16;shift+=8)result|=Math.floor(((a>>>shift)&255)*(1-f)+((b>>>shift)&255)*f)<<shift;return result;}
  function color(c,t,index){return mix(c.color,c.secondary,.5+.5*Math.sin(index*1.7+(c.cycle_seconds>0?t*TAU/c.cycle_seconds:0)));}
  function draw(kind,seconds){
    const c=config?.[kind];if(!c)throw new Error('Load fun-faces-config.json before rendering');
    const out=new Uint32Array(4096);out.fill(c.background);
    const t=Math.max(0,Number.isFinite(seconds)?seconds:0)*c.speed;
    const dot=(x,y,col)=>{if(x>=0&&y>=0&&x<64&&y<64)out[y*64+x]=col;};
    function line(x,y,tx,ty,col){const dx=Math.abs(tx-x),sx=x<tx?1:-1,dy=-Math.abs(ty-y),sy=y<ty?1:-1;let error=dx+dy;for(;;){dot(x,y,col);if(x===tx&&y===ty)break;const twice=error*2;if(twice>=dy){error+=dy;x+=sx;}if(twice<=dx){error+=dx;y+=sy;}}}
    if(kind==='lava'){
      const blobs=[];
      for(let i=0;i<c.count;i++)blobs.push({x:32+Math.sin(t*(.28+.08*hash(i+9))+i*2.4)*c.wobble,y:32+Math.sin(t*(.36+.14*hash(i+21))+i*2.1)*26,r:(c.size*(.8+.4*hash(i+31)))**2});
      const low=color(c,t,0),high=color(c,t,1.8);
      for(let y=0;y<64;y++)for(let x=0;x<64;x++){
        let field=0;for(const b of blobs)field+=b.r/((x-b.x)**2+(y-b.y)**2+1);
        if(field<c.threshold*.5)continue;
        let body=mix(low,high,y/63*.7+clamp(field/c.threshold-1)*.3);
        if(field<c.threshold)body=mix(c.background,body,(field/c.threshold-.5)*.55);
        else if(field<c.threshold*1.2)body=mix(body,c.highlight,.18);
        dot(x,y,body);
      }
    }else if(kind==='warp'){
      const rotation=t*c.twist,cs=Math.cos(rotation),sn=Math.sin(rotation);
      for(let i=0;i<c.count;i++){
        const depth=1-fract(hash(i+101)+t*.24),scale=c.spread/(.15+depth),ax=hash(i*2+201)*2-1,ay=hash(i*2+202)*2-1,dx=ax*cs-ay*sn,dy=ax*sn+ay*cs,x=Math.round(32+dx*scale),y=Math.round(32+dy*scale);
        if(x<0||y<0||x>=64||y>=64)continue;
        const tail=c.spread/(.15+depth+c.trail*.016),col=mix(c.background,color(c,t,i*.31),.25+.75*(1-depth));
        line(Math.round(32+dx*tail),Math.round(32+dy*tail),x,y,col);if(depth<.32)dot(x,y,mix(col,c.highlight,.65));
      }
    }else if(kind==='jellyfish'){
      for(let i=0;i<c.bubbles;i++){
        const x=Math.round(hash(i+301)*63+Math.sin(t+i)*1.5),y=Math.floor(63*(1-fract(hash(i+321)+t*(.025+hash(i+341)*.018)))),col=mix(c.background,c.secondary,.25);
        dot(x-1,y,col);dot(x+1,y,col);dot(x,y-1,col);dot(x,y+1,col);
      }
      for(let i=0;i<c.count;i++){
        const size=c.size*(.8+hash(i+401)*.4),cx=Math.round(9+(i+.5)*46/c.count+Math.sin(t*.7+i*2.2)*4),cy=Math.round(21+hash(i+421)*22+Math.sin(t*1.4+i*2)*4),col=color(c,t,i*1.3);
        for(let arm=0;arm<c.tentacles;arm++){
          const start=cx-size*.65+arm*size*1.3/(c.tentacles-1);
          for(let d=0;d<=c.tentacle_length;d++)dot(Math.round(start+Math.sin(d*.45-t*3+i+arm)*c.sway*d/c.tentacle_length),cy+d,mix(col,c.background,d/c.tentacle_length*.7));
        }
        for(let dy=-Math.ceil(size);dy<=0;dy++)for(let dx=-Math.ceil(size);dx<=Math.ceil(size);dx++){
          if(dx*dx+dy*dy>size*size)continue;
          let body=mix(col,c.background,.1+.35*(dy+size)/size);if(dx<0&&dy<-size*.45)body=mix(body,c.highlight,.35);dot(cx+dx,cy+dy,body);
        }
        const blink=fract(t*.18+i*.23)>.95;
        for(const eye of [-1,1]){dot(cx+eye*2,cy-2,blink?c.ink:c.highlight);if(!blink)dot(cx+eye*2,cy-1,c.ink);}dot(cx,cy,c.ink);
      }
    }else{
      for(let i=0;i<c.count;i++){
        const cycle=t/c.burst_seconds+i/c.count,phase=fract(cycle),seed=i*97+Math.floor(cycle)*13,cx=14+hash(seed+501)*36,cy=20+hash(seed+521)*20,col=color(c,t,seed*.2);
        if(phase<.22){const y=63-(63-cy)*phase/.22;for(let tail=0;tail<=c.trail+1;tail++)dot(Math.round(cx),Math.round(y+tail),mix(col,c.background,tail/(c.trail+2)));dot(Math.round(cx),Math.round(y),c.highlight);continue;}
        const age=(phase-.22)/.78;
        for(let j=0;j<c.particles;j++){
          const angle=TAU*j/c.particles+hash(seed+541)*TAU,reach=c.size*(.55+.45*hash(j+seed+561)),vx=Math.cos(angle)*reach,vy=Math.sin(angle)*reach;
          for(let tail=c.trail;tail>=0;tail--){const a=age-tail*.025;if(a<0)continue;const radius=a*(1.4-.45*a),fall=c.gravity*a*a;let spark=mix(c.background,col,(1-age)*(1-tail/(c.trail+1)));if(!tail&&age<.15)spark=mix(spark,c.highlight,.6);dot(Math.round(cx+vx*radius),Math.round(cy+vy*radius+fall),spark);}
        }
      }
    }
    return out;
  }
  function raster(w,seconds){
    if(!Number.isInteger(w.w)||!Number.isInteger(w.h)||w.w<1||w.h<1||w.w>64||w.h>64||!kinds.includes(w.type))throw new Error('Invalid fun face size or kind');
    const pixels=draw(w.type,seconds),out=new Uint8ClampedArray(w.w*w.h*4);
    for(let y=0;y<w.h;y++)for(let x=0;x<w.w;x++){
      const c=pixels[Math.floor((y+.5)*64/w.h)*64+Math.floor((x+.5)*64/w.w)],at=(y*w.w+x)*4;
      out[at]=Math.round(((c>>>19)&31)*255/31);out[at+1]=Math.round(((c>>>10)&63)*255/63);out[at+2]=Math.round(((c>>>3)&31)*255/31);out[at+3]=255;
    }
    return out;
  }
  const api={kinds,configure,raster};if(node)module.exports=api;else root.FunFaces=api;
})(typeof globalThis!=='undefined'?globalThis:this);
