// Black-box interaction through the local workshop. All visual evidence is the actual output canvas,
// not a reconstruction of the filter or the model. Optional working directory for captured states.
const {chromium}=require('playwright'),assert=require('assert/strict'),fs=require('fs'),path=require('path'),{pathToFileURL}=require('url');
const opts={headless:true,...(process.env.CHROMIUM_PATH?{executablePath:process.env.CHROMIUM_PATH}:{}),args:process.env.CHROMIUM_FLAGS?JSON.parse(process.env.CHROMIUM_FLAGS):['--no-sandbox','--disable-dev-shm-usage']},html=path.resolve(process.argv[2]||'PhotoCoatStudio.html'),out=process.argv[3];
(async()=>{const b=await chromium.launch(opts);try{const p=await b.newPage({viewport:{width:1360,height:1080}}),network=[],errors=[];p.on('request',r=>{if(/^https?:/.test(r.url()))network.push(r.url())});p.on('pageerror',e=>errors.push(e.message));
 const get=id=>p.locator('#'+id),tool=t=>p.locator('[data-mode="'+t+'"]').click(),stable=()=>p.waitForFunction(()=>ready&&!dirty&&baked&&ed.mask&&!document.querySelector('#save').disabled,null,{timeout:45000});
 await p.goto(pathToFileURL(html).href);await stable();await get('sample2').click();await p.waitForFunction(()=>sampleId===2);await stable();
 const screen=async (u,v)=>{await get('photo').scrollIntoViewIfNeeded();return p.evaluate(([u,v])=>{const r=viewport(),b=C.getBoundingClientRect();return [b.x+(r.x+u*r.w)*b.width/C.width,b.y+(r.y+v*r.h)*b.height/C.height]},[u,v])};
 const drag=async(ps)=>{const xy=[];for(const pt of ps)xy.push(await screen(...pt));await p.mouse.move(...xy[0]);await p.mouse.down();for(const pt of xy.slice(1))await p.mouse.move(...pt,{steps:6});await p.mouse.up();};
 const click=id=>get(id).click(),sel=(u,v)=>p.evaluate(([u,v])=>ed.mask[(v*source.height|0)*source.width+(u*source.width|0)],[u,v]);
 const frames=[],log=[];async function cap(name,checkStable=true){if(checkStable)await stable();await p.mouse.move(2,2);await p.evaluate(()=>new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r))));
  const z=await p.evaluate(()=>{const H=a=>{let h=2166136261;for(let i=0;i<a.length;i++)h=Math.imul(h^a[i],16777619);return (h>>>0).toString(16)};
  const ss=source.getContext('2d').getImageData(0,0,source.width,source.height).data, vis=vx.getImageData(0,0,V.width,V.height).data;
  const mask=new ImageData(source.width,source.height);for(let i=0;i<ed.mask.length;i++){const a=ed.mask[i],k=i*4;mask.data[k]=mask.data[k+1]=mask.data[k+2]=a;mask.data[k+3]=255;}
  const mc=document.createElement('canvas');mc.width=source.width;mc.height=source.height;mc.getContext('2d').putImageData(mask,0,0);
  const pic=c=>c.toDataURL('image/png').split(',')[1],r=viewport();return {meta:{mode,op:ed.op,brush:IntegerSafe(+$('brushSize').value),zoom:ed.zoom,selected:$('selMeter').textContent,fr:frame,source:H(ss),mask:H(ed.mask),uv:baked?H(baked.data):null,preview:H(vis),save:!$('save').disabled,history:ed.past.length,worker:coatWorkerJobs,size:[source.width,source.height],viewport:r},photo:pic(C),cat:pic(V),style:pic(S),mask:pic(mc),uv:pic(A)};function IntegerSafe(x){return Math.round(x)}});
  const meta=z.meta;meta.name=name;log.push(meta);if(out){for(const key of ['photo','cat','style','mask','uv'])fs.writeFileSync(path.join(out,name+'-'+key+'.png'),Buffer.from(z[key],'base64'))}return meta;}
 const start=await cap('00-example');assert.ok(await p.locator('#polarity').isVisible()&&await p.locator('[data-mode="leaf"]').isVisible());
 await click('blankSel');await p.waitForFunction(()=>dirty&&!baked&&document.querySelector('#status').textContent.includes('选区为空'));const blank=await cap('01-blank',false);assert.ok(!blank.save);
 await click('addSel');await tool('circle');await drag([[.23,.22],[.51,.50]]);const head=await cap('02-shape');assert.ok(await sel(.367,.356)>240);
 await tool('leaf');await get('brushSize').evaluate(e=>{e.value=124;e.dispatchEvent(new Event('input',{bubbles:true}))});await drag([[.397,.434],[.449,.399],[.503,.37],[.566,.364],[.628,.387],[.662,.433],[.65,.483]]);const union=await cap('03-leaf');assert.ok(await sel(.367,.356)>240&&await sel(.566,.364)>240);
 await click('subSel');await tool('brush');await get('brushSize').evaluate(e=>{e.value=60;e.dispatchEvent(new Event('input',{bubbles:true}))});await drag([[.58,.31],[.55,.34],[.529,.367],[.507,.387]]);const cut=await cap('04-sub');assert.ok(await sel(.54,.359)<40&&await sel(.367,.356)>240);
 await tool('rubber');await get('brushSize').evaluate(e=>{e.value=48;e.dispatchEvent(new Event('input',{bubbles:true}))});await drag([[.326,.304],[.36,.326],[.384,.355]]);
 const erased=await cap('05-eraser');assert.ok(await sel(.36,.326)<45&&await sel(.54,.359)<45);
 const zpt=await screen(.419,.389);await p.mouse.move(...zpt);await p.mouse.wheel(0,-315);await p.waitForFunction(()=>ed.zoom>1.8);const zoom=await cap('06-zoom');assert.equal(zoom.mask,erased.mask);assert.equal(zoom.uv,erased.uv);assert.equal(zoom.preview,erased.preview);await click('fitView');
 await p.keyboard.press('Control+z');const undo=await cap('07-undo');for(const k of ['mask','uv','preview'])assert.equal(undo[k],cut[k],k+' did not fully undo eraser');
 await p.keyboard.press('Control+z');const restored=await cap('08-undo2');for(const k of ['mask','uv','preview'])assert.equal(restored[k],union[k],k+' did not restore the post-union state');
 await p.keyboard.press('Control+Shift+z');const redo=await cap('09-redo');for(const k of ['mask','uv','preview'])assert.equal(redo[k],cut[k],k+' failed redo');
 for(const [a,z] of [[blank,head],[head,union],[union,cut],[cut,erased]]){assert.notEqual(a.mask,z.mask);assert.notEqual(a.uv,z.uv);assert.notEqual(a.preview,z.preview,'right cat did not change: '+a.name+'→'+z.name)}
 for(const s of log)assert.equal(s.source,start.source,'original photo was modified');assert.deepEqual(network,[]);assert.deepEqual(errors,[]);
 if(out)fs.writeFileSync(path.join(out,'preset-check.json'),JSON.stringify({states:log,errors,network},null,2)+'\n');console.log(JSON.stringify(log.map(({name,mask,uv,preview,selected})=>({name,mask,uv,preview,selected})),null,2));
 }finally{await b.close()}})().catch(e=>{console.error(e);process.exitCode=1;});
