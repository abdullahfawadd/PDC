from pathlib import Path
import base64
s=Path('offline-template.html').read_text(encoding='utf8')
s=s.replace('url(fleet.png)','url(data:image/png;base64,'+base64.b64encode(Path('fleet.png').read_bytes()).decode()+')')
s=s.replace("fetch('plan.json').then(v=>v.json())","Promise.resolve("+Path('plan.json').read_text()+")")
Path('RouteOptima.html').write_text(s,encoding='utf8')

