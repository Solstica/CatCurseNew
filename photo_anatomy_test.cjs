// Offline test: node photo_anatomy_test.cjs [PhotoCoatStudio.html]
const {readFileSync}=require('fs'),vm=require('vm'),assert=require('assert');
const path=require('path'), source=readFileSync(process.argv[2]||path.join(__dirname,'PhotoCoatStudio.html'),'utf8');
const key='(function(root, make)',start=source.indexOf(key),end=source.indexOf('(function(root,make)',start+key.length);
assert(start!==-1&&end>start);const ctx={};vm.createContext(ctx);vm.runInContext(source.substring(start,end),ctx);const api=ctx.CatPhotoTexture;
const w=186,h=164,fr=[.06,.035,.88,.92];
function make(angle,dirty,disjoint=false){
 const im=new Uint8ClampedArray(w*h*4);const d=58,cs=Math.cos(angle),sn=Math.sin(angle);
 const vx=83,vy=61, eye=(u,v)=>[(vx+d*(cs*u-sn*v))/w,(vy+d*(sn*u+cs*v))/h],eyes=[eye(-.5,0),eye(.5,0)],nose=eye(.07,.48);
 for(let y=0;y<h;y++)for(let x=0;x<w;x++){
  const rawx=(x+.5-vx)/d,rawy=(y+.5-vy)/d,u=cs*rawx+sn*rawy,v=-sn*rawx+cs*rawy, du=u-.07,dv=v-.48,k=4*(y*w+x);
  const color=(.25+.4*u+.3*v)>.16?[201,146,89]:[166,106,58];
  let r=color[0],g=color[1],b=color[2],a=(Math.abs(u)<1.19&&v>-.8&&v<1.45)?255:0;
  // Two dark source eyes + bright iris, invariant to the swapped test marker.
  for(const ix of [-.5,.5])if(Math.hypot((u-ix)/.16,v/.11)<1){r=19;g=64;b=63;}
  const pad=Math.hypot(du/.18,dv/.11)<1,
   line=Math.abs(du)<.025&&dv>=.03&&dv<.27,
   smile=Math.abs(dv-(.29-.21*(Math.abs(du)/.35)**2))<.032&&Math.abs(du)<.35,
   lip=Math.hypot(du/.18,(dv-.34)/.13)<1;
  if(dirty&&(pad||line||smile||lip)){
   if(dirty===1){r=pad?247:32;g=pad?3:12;b=pad?134:19;}
   else {r=pad?12:211;g=pad?4:9;b=pad?9:145;}
  }
  if(disjoint)a=Math.hypot(du/.12,dv/.10)<1?255:0;
  im.set([r,g,b,a],k);
 } return {img:{data:im,width:w,height:h},eyes,nose};}
let count=0,soft=0,quant=0;
for(const ang of [-.38,0,.31])for(const levels of [0,4])for(const cleanEyes of [false,true]){
 const base=make(ang,0), dirty=make(ang,1);
 const opt={box:[0,0,1,1],faceBox:fr,eyes:base.eyes,nose:base.nose,maskMode:'crop',removeFeatures:cleanEyes,
 style:{levels,strength:.76,sharpness:.65},maxSide:210};
 const a=api.analyze(base.img,opt),b=api.analyze(dirty.img,opt),ab=api.bake(a,opt),bb=api.bake(b,opt);
 assert.equal(Buffer.compare(Buffer.from(a.mask),Buffer.from(b.mask)),0,'source alpha changed');
 assert.equal(Buffer.compare(Buffer.from(a.rgba),Buffer.from(b.rgba)),0,'mark leaked through source cleanup');
 assert.equal(Buffer.compare(Buffer.from(ab.rgba),Buffer.from(bb.rgba)),0,'mark leaked into atlas');count++;
 if(levels)quant++;else soft++;
}
const q=make(0,1),opt={box:[0,0,1,1],faceBox:fr,eyes:q.eyes.slice().reverse(),nose:q.nose,maskMode:'crop',style:{levels:4}};
let a=api.analyze(q.img,{...opt,removeFeatures:false}),b=api.analyze(q.img,{...opt,removeFeatures:true});
const left=((q.eyes[0][0]*w)|0)+((q.eyes[0][1]*h)|0)*w;
assert(Math.abs(a.rgba[left*4]-b.rgba[left*4])>50,'optional source eye cleaning no longer works');
const iso=make(0,1,true);
const alone=api.analyze(iso.img,{box:[0,0,1,1],faceBox:fr,eyes:iso.eyes,nose:iso.nose,maskMode:'crop',style:{levels:0},removeFeatures:false});
let colors=new Set;for(let k=0;k<w*h;k++)if(alone.mask[k]===255)colors.add(Array.from(alone.rgba.slice(k*4,k*4+3)).join(','));
assert(colors.size<=2,'disconnected masked feature retained texture');
console.log(JSON.stringify({synthetic_pose_style_switch_pairs:count,soft,quant,changedRGBA:0,changedAtlasBytes:0,outputMaskDifferences:0,optionalEyeSwitch:true,detachedFeatureDistinctColours:colors.size}));
