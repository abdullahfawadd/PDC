from pathlib import Path
import base64
def inline_image(s,name):
 return s.replace('url('+name+')','url(data:image/png;base64,'+base64.b64encode(Path(name).read_bytes()).decode()+')')
s=inline_image(Path('offline-template.html').read_text(encoding='utf8'),'fleet.png')
s=s.replace("fetch('plan.json').then(v=>v.json())","Promise.resolve("+Path('plan.json').read_text()+")")
Path('Offline.html').write_text(s,encoding='utf8')
s=inline_image(Path('index.html').read_text(encoding='utf8'),'concept.png')
s=s.replace("new URL('buildings.json',location.href).href",Path('buildings.json').read_text())
s=s.replace('<link rel=stylesheet href=map.css>','<style>'+Path('map.css').read_text(encoding='utf8')+'</style>')
for name in ('icons.js','map.js'):
 s=s.replace('<script src='+name+'></script>','<script>'+Path(name).read_text(encoding='utf8').replace('</script','<\\/script')+'</script>')
s=s.replace('async function start()', 'const saved=['+Path('plan.json').read_text()+','+Path('mpi.json').read_text()+'];async function start()').replace("await (await fetch('plan.json')).json()","saved[0]").replace("await (await fetch(id==='cpu'?'mpi.json':'plan.json')).json()","saved[+(id==='cpu')]")
Path('RouteOptima.html').write_text(s,encoding='utf8')
