import osmium, networkx as nx,math
G=nx.DiGraph()
for w in osmium.FileProcessor('city.pbf').with_locations():
 if not w.is_way() or w.tags.get('highway') not in 'primary secondary tertiary residential unclassified living_street primary_link secondary_link tertiary_link'.split() or w.tags.get('access') in ('private','no'):continue
 p=[(n.lon,n.lat) for n in w.nodes]
 for a,b in zip(p,p[1:]):
  d=round(math.hypot((a[0]-b[0])*80500,(a[1]-b[1])*111200),2)
  if w.tags.get('oneway')!='-1':G.add_edge(a,b,d=d)
  if w.tags.get('oneway') not in ('1','yes','true') and w.tags.get('junction')!='roundabout':G.add_edge(b,a,d=d)
G=G.subgraph(max(nx.strongly_connected_components(G),key=len))
I={p:i for i,p in enumerate(G)}
print(len(G),G.size())
with open('city.txt','w') as f:
 print(len(G),G.size(),file=f)
 for x,y in G:print(round((x-7.4)*80500),round((43.75-y)*111200),file=f)
 for a,b,d in G.edges(data='d'):print(I[a],I[b],d,file=f)
