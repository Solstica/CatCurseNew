// Run under Playwright in an offline Chromium session. Delay only decoding (not data or app computations)
// to deterministically exercise an old paint job during load of a new file.
const pw=require('playwright'),{pathToFileURL}=require('url'),fs=require('fs'),path=require('path'),assert=require('assert/strict');
const html=path.resolve(process.argv[2]||'PhotoCoatStudio.html'),out=process.argv[3];const opt={headless:true,...(process.env.CHROMIUM_PATH?{executablePath:process.env.CHROMIUM_PATH}:{}),args:process.env.CHROMIUM_FLAGS?JSON.parse(process.env.CHROMIUM_FLAGS):['--no-sandbox','--disable-dev-shm-usage']};
(async()=>{const b=await pw.chromium.launch(opt);try{const p=await b.newPage({viewport:{width:1260,height:1080}}),pageerrors=[],net=[];p.on('request',r=>{if(/^https?:/.test(r.url()))net.push(r.url())});p.on('pageerror',e=>pageerrors.push(e.message));
 await p.addInitScript(()=>{const Native=window.Image;window.Image=class extends Native {set src(v){if(window.__nextDecodeDelay&&v.startsWith('blob:')){const dt=window.__nextDecodeDelay;window.__nextDecodeDelay=0;setTimeout(()=>super.src=v,dt);}else super.src=v;}get src(){return super.src;}}});
 await p.goto(pathToFileURL(html).href);const readyAt=async nm=>p.waitForFunction(n=>ready&&!dirty&&!!baked&&document.getElementById('filename').textContent===n,nm,{timeout:30000});await readyAt('异瞳白猫');
 const mk=async(str,x,y)=>Buffer.from(await p.evaluate(([col,w,h])=>{const c=document.createElement('canvas');c.width=w;c.height=h;const g=c.getContext('2d');g.fillStyle=col;g.fillRect(0,0,w,h);g.fillStyle='rgba(255,255,255,.1)';g.fillRect(w*.63,0,w*.37,h);return c.toDataURL().split(',')[1];},[str,x,y]),'base64');
 const pixels=(name,buffer)=>({name,mimeType:'image/png',buffer});
 const w=255,h=197,red=await mk('#cd2030',w,h),blue=await mk('#2f4dd5',w,h);
 const sums=()=>p.evaluate(()=>{const q=(img,arr,step=4)=>{let r=0,g=0,b=0,n=0;for(let k=0;k<arr.length;k+=4*step){if(arr[k+3]<128)continue;r+=arr[k];g+=arr[k+1];b+=arr[k+2];n++}return [r,g,b].map(x=>Math.round(x/n))};return {source:q(null,imgData.data),uv:q(null,baked.data),fakeSkin:skinBytes().length,worker:coatWorkerJobs,preview:document.querySelector('#previewMode').textContent};});
 await p.locator('#file').setInputFiles(pixels('red.png',red));await readyAt('red.png');const before=await sums();assert.ok(before.uv[0]-before.uv[2]>90);
 await p.locator('#levels').selectOption('2');
 const tokenBefore=await p.evaluate(()=>sourceToken);
 await p.evaluate(()=>{window.__nextDecodeDelay=1800;});await p.locator('#file').setInputFiles(pixels('blue.png',blue));
 await p.waitForFunction(t=>sourceToken>t&&openingImage&&dirty&&document.getElementById('save').disabled&&document.getElementById('png').disabled&&document.getElementById('generate').disabled&&document.getElementById('filename').textContent==='red.png',tokenBefore,{timeout:1200});
 await p.waitForTimeout(650);assert.ok(await p.locator('#save').isDisabled());assert.ok(await p.locator('#previewMode').innerText().then(v=>v.includes('换图')));
 await readyAt('blue.png');const after=await sums();const {source,uv}=after;assert.ok(source[2]-source[0]>100,'expected blue source');
 const blueSkin=await p.evaluate(()=>Array.from(skinBytes()));
 await p.locator('#file').setInputFiles({name:'broken.png',mimeType:'image/png',buffer:Buffer.from('broken')});
 await p.waitForFunction(()=>document.querySelector('#status').textContent.includes('已保留上一张')&&!document.querySelector('#save').disabled,null,{timeout:25000});
 assert.deepEqual(blueSkin,await p.evaluate(()=>Array.from(skinBytes())),'Invalid source must preserve the blue skin and edits');
 const diag={before,after,pass:uv[2]-uv[0]>90,exportDisabledDuringDecode:true,failedImportRestoredExactSkin:true,errors:pageerrors,requests:net};console.log(JSON.stringify(diag));if(out)fs.writeFileSync(out,JSON.stringify(diag,null,2)+'\n');
 assert.ok(diag.pass,'Blue displayed in editor but stale RED remains in the generated UV');assert.deepEqual(pageerrors,[]);assert.deepEqual(net,[]);
 }finally{await b.close()}})().catch(e=>{console.error(e);process.exitCode=1;});
