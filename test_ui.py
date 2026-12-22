from pathlib import Path
from playwright.sync_api import sync_playwright
import threading,http.server,sys
from PIL import Image
s=http.server.ThreadingHTTPServer(('127.0.0.1',0),http.server.SimpleHTTPRequestHandler)
threading.Thread(target=s.serve_forever,daemon=True).start()
with sync_playwright() as p:
 b=p.chromium.launch(channel='chrome',args=['--enable-unsafe-swiftshader'])
 page=b.new_page(viewport={'width':1440,'height':940})
 page.on('pageerror',lambda e:print(e))
 page.on('console',lambda e:print(e.text[:100]) if e.type=='error' else None)
 page.goto(sys.argv[1] if len(sys.argv)>1 else 'http://127.0.0.1:'+str(s.server_port))
 page.wait_for_selector('#list button',timeout=15000)
 page.wait_for_timeout(4500)
 page.screenshot(path='dashboard.png',full_page=True)
 i=Image.open('dashboard.png');i.thumbnail((760,520));i.save('thumb.png')
 print(page.locator('.pin').count())
 page.select_option('#van','1')
 page.locator('#list button').nth(12).click()
 page.click('#fleet')
 page.fill('#panel input','005')
 page.locator('#results button').first.click()
 page.click('#analytics')
 page.click('#cpu')
 page.wait_for_selector('#run:has-text("CPU")')
 page.set_input_files('#file','plan.json')
 page.wait_for_selector('#run:has-text("CUDA")')
 with page.expect_download() as dl:page.click('#csv')
 assert len(dl.value.path().read_text().splitlines())==20001
 page.set_viewport_size(dict(width=390,height=844))
 print(page.evaluate('document.body.scrollWidth'))
 if len(sys.argv)>1:
  import gzip,base64
  page.goto('about:blank')
  page.goto(sys.argv[1]+'/#plan='+base64.b64encode(gzip.compress(Path('mpi.json').read_bytes())).decode())
  page.wait_for_selector('#run:has-text("CPU")',timeout=20000)
  print('handoff ok')
 b.close()

