import json,sys
p=json.load(open(sys.argv[1] if len(sys.argv)>1 else 'plan.json'))
f=open('city.txt')
n,m=map(int,next(f).split())
assert [list(map(int,next(f).split())) for _ in range(n)]==p['nodes']
edges={}
for line in f:
 a,b,w=line.split()
 edges[int(a),int(b)]=float(w)
seen=set()
assert len(p['routes'])==500
for r in p['routes']:
 path=r['path']
 assert path[0]==path[-1] and len(r['stops'])==40
 t=l=k=0
 for i,u,a,b,arrival in r['stops']+[[None,path[0],0,99999,r['seconds']]]:
  while path[k]!=u:
   w=edges[path[k],path[k+1]]
   l+=w
   t+=w/6
   k+=1
  t=max(t,a)
  assert t<=b and abs(t-arrival)<1.02
  t+=60
  if i!=None:seen.add(i)
 assert k==len(path)-1 and abs(l-r['meters'])<.1
assert seen==set(range(20000))
print('PASS 500 closed road paths, 20000 unique on-time parcels',p['seconds'],'s',p['ranks'],'processes')
