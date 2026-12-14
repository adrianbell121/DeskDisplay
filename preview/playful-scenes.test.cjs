const {test}=require('node:test'),assert=require('node:assert/strict');
const S=require('./scene.js'),Store=require('./studio-state.js');

test('five playful presets compile as live backgrounds with independent clocks',()=>{
  const faces=S.playfulFaces();assert.equal(faces.length,5);
  faces.forEach((face,i)=>{
    const bytes=S.compile(face);assert.equal(bytes[8],29+i);
    assert.equal(face.widgets.at(-1).type,'clock');
    assert.ok(bytes.length<2048,'animation must stay live, not a sampled sprite');
    const image=S.render(face,2,new Date(2026,10,12,10,8));assert.equal(image.length,64*64*4);
    for(let p=3;p<image.length;p+=4)assert.equal(image[p],255);
    const background=face.widgets[0];
    for(const change of [{speed:2},{effect:'bob'},{rotation:90},{flipX:true},{animation:{keys:[{t:0,x:0,y:0,scale:1,opacity:1}]}}])assert.throws(()=>S.compile({...face,widgets:[{...background,...change}]}),/JSON settings/);
  });
});

test('catalog upgrade adds five presets once without changing saved designs or selection',()=>{
  const old=Store.fresh(),types=new Set(S.playful.map(([type])=>type));old.catalogVersion=5;
  old.faces=old.faces.filter(f=>!types.has(f.widgets[0]?.type));old.library=old.library.filter(w=>!types.has(w.type));
  old.faces[0].name='My beloved island';old.defaultFaceId=old.faces[0].id;
  const before=S.clone(old),next=Store.clean(old);
  assert.deepEqual(old,before);assert.deepEqual(next.faces.slice(0,old.faces.length),old.faces);
  assert.equal(next.faces.length,old.faces.length+5);assert.equal(next.selected,old.selected);assert.equal(next.defaultFaceId,old.defaultFaceId);
  assert.deepEqual(Store.clean(next),next);
  next.faces=next.faces.filter(f=>f.id!=='boids-v1');next.library=next.library.filter(w=>w.type!=='boids');
  assert.deepEqual(Store.clean(next),next,'deliberately removed presets stay removed');
});

test('catalog upgrade respects full library and face limits',()=>{
  const state=Store.fresh();state.catalogVersion=5;
  state.faces=Array.from({length:60},(_,i)=>({...S.clone(state.faces[0]),id:'full-'+i}));
  state.library=Array.from({length:128},(_,i)=>({...S.clone(state.library[0]),id:'widget-'+i}));
  state.selected=state.faces[0].id;
  const next=Store.clean(state);assert.equal(next.faces.length,60);assert.equal(next.library.length,128);
});
