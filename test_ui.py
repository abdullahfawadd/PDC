from playwright.sync_api import sync_playwright
import threading,http.server
s=http.server.ThreadingHTTPServer(('127.0.0.1',0),http.server.SimpleHTTPRequestHandler)
threading.Thread(target=s.serve_forever,daemon=True).start()
with sync_playwright() as p:
 b=p.chromium.launch(channel='chrome')
 page=b.new_page()
 page.on('pageerror',lambda e:print(e))
 page.goto('http://127.0.0.1:'+str(s.server_port))
 page.wait_for_selector('#list section',timeout=5000)
 page.screenshot(path='dashboard.png',full_page=True)
 page.click('#next')
 assert page.inner_text('#title')=='Van 002'
 page.click('#mode')
 page.locator('#list section').nth(12).click()
 with page.expect_download() as dl:page.click('#csv')
 assert len(dl.value.path().read_text().splitlines())==20001
 page.set_viewport_size(dict(width=390,height=844))
 print(page.evaluate('document.body.scrollWidth'))
 b.close()
