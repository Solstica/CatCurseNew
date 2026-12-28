from pathlib import Path
from playwright.sync_api import sync_playwright
import struct,math,sys,json,os
root=Path(sys.argv[1]).resolve();qa=Path(sys.argv[2]).resolve();qa.mkdir(parents=True,exist_ok=True);out={}
real=bytearray((root/'examples/Chelsea-4level.cattex').read_bytes())
bg=bytearray(real);fac=bytearray(real)
for y in range(128):
 for x in range(128):
  pos=32+3*(y*384+x);pix=[150+x//12,145+y//9,105+y//12]
  bg[pos:pos+3]=fac[pos:pos+3]=bytes(pix)
  if ((x-64)/8)**2+((y-88)/6)**2<1 or ((x-64)/10)**2+((y-102)/4)**2<1 or (abs(x-64)<=2 and 88<y<102):fac[pos:pos+3]=bytes([237,1,98])
(qa/'legacyface-donor.cattex').write_bytes(bg);(qa/'legacyface-marker.cattex').write_bytes(fac)
with sync_playwright() as p:
 b=p.chromium.launch(executable_path=os.environ.get('CHROMIUM_BIN') or None,headless=True,args=['--disable-dev-shm-usage']);page=b.new_page(accept_downloads=True)
 errors=[];page.on('pageerror',lambda e: errors.append(str(e)));page.goto((root/'LegacyFaceClean.html').as_uri());out['version']=b.version
 def inp(f):
  page.locator('#file').set_input_files(str(f));page.wait_for_function("!document.getElementById('save').disabled")
 def exp(name):
  with page.expect_download() as d:page.locator('#save').click()
  save=qa/name;d.value.save_as(str(save));return save.read_bytes()
 inp(qa/'legacyface-donor.cattex');bgout=exp('legacyface-cleanbase.cattex')
 inp(qa/'legacyface-marker.cattex');outb=exp('legacyface-cleanmarker.cattex')
 assert bgout==outb,'Facial test marker leaked through legacy edit'
 assert outb[:32]==real[:32];diff=[]
 for y in range(256):
  for x in range(384):
   i=32+3*(y*384+x)
   if outb[i:i+3]!=fac[i:i+3]:
    assert x<128 and y<128;diff.append((x,y))
 out['changedFrontTexels']=len(diff);out['unchangedCharts']=5;out['markerVsUnmarkedExportBytesChanged']=0
 inp(root/'examples/Chelsea-4level.cattex');a=page.locator('#after').evaluate("(el)=>el.toDataURL()");box=page.locator('#before').bounding_box()
 page.mouse.click(box['x']+box['width']*.24,box['y']+box['height']*.62);page.locator('#before').press('ArrowRight');c=page.locator('#after').evaluate("(el)=>el.toDataURL()");assert c!=a
 page.locator('#rw').fill('11');page.locator('#rh').fill('12');page.locator('#reset').click();assert page.locator('#after').evaluate("(el)=>el.toDataURL()")==a
 page.locator('#file').set_input_files({'name':'broken.cattex','mimeType':'application/octet-stream','buffer':b'bad'});page.wait_for_function("document.getElementById('save').disabled && document.getElementById('status').textContent.includes('294944')");out['rejectMalformed']=True
 assert not errors,errors;out['pageerrors']=errors;b.close()
print(json.dumps(out))
