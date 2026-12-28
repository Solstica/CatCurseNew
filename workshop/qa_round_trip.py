"""Black-box painted selection -> 3 actual preview canvases + downloaded native skin.
Usage: CHROMIUM_BIN=... python workshop/qa_round_trip.py PhotoCoatStudio.html TEST_OUTPUT
All pixel checks use only synthetic red/blue patches and the real file:// controls.
"""
import os, sys, hashlib, json, struct
from pathlib import Path
from playwright.sync_api import sync_playwright, expect
from PIL import Image,ImageDraw
root=Path(sys.argv[1]).resolve(); out=Path(sys.argv[2]).resolve();out.mkdir(exist_ok=True,parents=True)
image=Image.new('RGBA',(400,300),'#ce3028');d=ImageDraw.Draw(image);d.rectangle((200,0,400,300),fill='#2056df')
d.ellipse((32,100,158,225),fill='#f7632b');d.rectangle((255,79,313,229),fill='#30a2dc')
src=out/'red-blue-fixture.png';image.save(src)
with sync_playwright() as pw:
  b=pw.chromium.launch(executable_path=os.getenv('CHROMIUM_BIN') or None,args=['--no-sandbox','--disable-dev-shm-usage','--disable-gpu','--no-zygote','--single-process'])
  p=b.new_page(viewport={'width':1334,'height':960},accept_downloads=True)
  errors=[];p.on('pageerror',lambda err:errors.append(str(err)))
  p.goto(root.as_uri());save=p.locator('#save');p.locator('#save:enabled').wait_for(timeout=60000)
  p.locator('#file').set_input_files(str(src))
  expect(p.locator('#filename')).to_have_text('red-blue-fixture.png',timeout=60000);p.locator('#save:enabled').wait_for(timeout=60000)
  p.locator('#blankSel').click();expect(p.locator('#status')).to_contain_text('选区为空',timeout=60000);expect(save).to_be_disabled()
  p.locator('[data-mode="rectshape"]').click();p.locator('#addSel').click()
  canvas=p.locator('#photo');canvas.scroll_into_view_if_needed();box=canvas.bounding_box()
  def rectangle(x1,y1,x2,y2):
    def coord(u,v):return (box['x']+box['width']*u,box['y']+box['height']*v)
    p.mouse.move(*coord(x1,y1));p.mouse.down();p.mouse.move(*coord(x2,y2),steps=10);p.mouse.up()
  def snapshot(name):
    p.locator('#save:enabled').wait_for(timeout=60000)
    # Wait for the browser's paint callback after worker completion, not a file-system timestamp.
    p.evaluate("() => new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)))")
    canvas_hash={}
    for k in ('styled','atlas','preview'):
      a=p.locator('#'+k).evaluate("(e)=>e.toDataURL()")
      canvas_hash[k]=hashlib.sha256(a.encode()).hexdigest()
    with p.expect_download() as dl:save.click()
    f=out/(name+'.cattex');dl.value.save_as(str(f));v=f.read_bytes()
    assert len(v)==294944 and v[:8]==b'CATUV101' and struct.unpack_from('<HH',v,8)==(384,256)
    rgb=v[32:];n=len(rgb)//3
    means=[round(sum(rgb[i::3])/n,2) for i in (0,1,2)]
    return {'canvases':canvas_hash,'skin':hashlib.sha256(v).hexdigest(),'meanRGB':means}
  rectangle(.06,.2,.44,.83);red=snapshot('A-left-red')
  assert red['meanRGB'][0]>red['meanRGB'][2]+70,red
  canvas.scroll_into_view_if_needed();box=canvas.bounding_box()
  rectangle(.58,.17,.95,.84);both=snapshot('B-union')
  assert red['skin']!=both['skin'] and all(red['canvases'][k]!=both['canvases'][k] for k in red['canvases']),(red,both)
  p.locator('#subSel').click();canvas.scroll_into_view_if_needed();box=canvas.bounding_box()
  rectangle(.035,.1,.48,.89);blue=snapshot('C-right-blue')
  assert blue['meanRGB'][2]>blue['meanRGB'][0]+70,blue
  assert all(blue['canvases'][k]!=both['canvases'][k] for k in blue['canvases'])
  p.locator('#undo').click();undo=snapshot('D-undo');assert both==undo
  p.locator('#redo').click();redo=snapshot('E-redo');assert blue==redo
  assert not errors,errors
  print(json.dumps({'chromium':b.version,'red':red,'union':both,'blue':blue,'undo_exact':True,'redo_exact':True,'pageerrors':errors},ensure_ascii=False))
  b.close()
