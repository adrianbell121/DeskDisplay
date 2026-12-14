const {test}=require('node:test'),assert=require('node:assert/strict'),{validate}=require('./board-animation-config.js');
const fields=[{group:'cellular',section:'',key:'update_ms',kind:'integer',min:1,max:60000},{group:'fun',section:'lava',key:'color',kind:'color'},{group:'boids',section:'',key:'color_mode',kind:'enum',choices:['solid','gradient','rainbow']}];
const sample=()=>({cellular:{update_ms:125},fun:{lava:{color:'#ff00aa'}},boids:{color_mode:'solid'}});
test('existing standalone config files open into the selected animation without changing other settings',()=>{
 const {openConfig}=require('./board-animation-config.js'),before=sample();
 assert.equal(openConfig({_comments:{},update_ms:250},before,'cellular',fields).cellular.update_ms,250);
 assert.equal(openConfig({color:'#123456'},before,'lava',fields).fun.lava.color,'#123456');
 assert.deepEqual(before,sample());
 assert.deepEqual(openConfig(sample(),before,'boids',fields),sample());
});
test('animation JSON can be exported, opened, and validated without losing values',()=>{const value=sample();assert.deepEqual(validate(JSON.parse(JSON.stringify(value)),fields),value);});
test('missing, unsafe, fractional and out-of-range settings are rejected',()=>{
 for(const bad of [null,{}, {...sample(),cellular:{update_ms:0}}, {...sample(),cellular:{update_ms:1.5}}, {...sample(),cellular:{update_ms:Infinity}}, {...sample(),fun:{lava:{color:'red'}}}, {...sample(),boids:{color_mode:'script'}}])assert.throws(()=>validate(bad,fields),/Invalid setting/);
});

const {openConfig,paintStroke}=require('./board-animation-config.js');
const C=require('./cellular-automata.js');
const borderConfig=()=>({...sample(),cellular:{...sample().cellular,...C.borderDefaults}});
const borderFields=()=>[...fields,...Object.entries(C.borderDefaults).map(([key,value])=>({
 group:'cellular',section:'',key,default:value,min:0,max:7,
 kind:key==='time_border_pixels'?'pixels':typeof value==='number'?'integer':'color',
}))];

test('older animation files get the border defaults while custom masks round-trip exactly',()=>{
 const before=borderConfig(),schema=borderFields(),point={x:3,y:5};
 const old=openConfig(sample(),before,'cellular',schema);
 assert.deepEqual(old,before);
 const oldCellular=openConfig({update_ms:250},before,'cellular',schema);
 assert.deepEqual(oldCellular.cellular,{...C.borderDefaults,update_ms:250});
 before.cellular.time_border_pixels=paintStroke(before.cellular,point,point,'2');
 const legacy=JSON.parse(JSON.stringify(before));legacy.cellular.time_border_color='#ff0000';
 assert.deepEqual(openConfig(legacy,borderConfig(),'cellular',schema),before);
});

test('fast brush strokes paint contiguous pixels and preserve the clock and nearby automatic pixels',()=>{
 const settings=borderConfig().cellular;
 assert.equal(paintStroke(settings,{x:7,y:7},{x:55,y:7},'2'),'');
 settings.time_border_pixels=paintStroke(settings,{x:2,y:10},{x:60,y:10},'2');
 assert.equal(settings.time_border_pixels.length,64*27);
 assert.equal(settings.time_border_pixels.slice(64*10+2,64*11),'22222'+'0'.repeat(49)+'22222'+'000');
 assert.equal(settings.time_border_pixels[64*4+10],String(C.borderPixel(10,22,C.borderDefaults)));
 const diagonal=paintStroke(settings,{x:0,y:0},{x:3,y:3},'1');
 for(let i=0;i<=3;i++)assert.equal(diagonal[i*64+i],'1');
 const erased=paintStroke({...settings,time_border_pixels:diagonal},{x:3,y:3},{x:3,y:3},'0');
 assert.equal(erased[3*64+3],'0');
 assert.equal(erased[2*64+2],'1');
});

test('invalid pixel masks and oversized automatic borders fail validation',()=>{
 const config=borderConfig(),schema=borderFields();
 for(const pattern of ['012','3'.repeat(64*27),'0'.repeat(64*27)+'\n',null]){
  config.cellular.time_border_pixels=pattern;
  assert.throws(()=>validate(config,schema),/Invalid setting: time_border_pixels/);
 }
 config.cellular.time_border_pixels='';
 config.cellular.time_border_outer_gap=7;
 assert.throws(()=>validate(config,schema),/total 7 pixels or less/);
});
