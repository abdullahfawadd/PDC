import osmium,json
features=[]
for w in osmium.FileProcessor('city.pbf').with_locations():
 if not w.is_way() or not w.tags.get('building') or len(w.nodes)<4 or not w.is_closed():continue
 try:h=float(w.tags.get('height') or 3*float(w.tags.get('building:levels','4')))
 except:h=12
 features.append(dict(type='Feature',properties=dict(h=min(h,160)),geometry=dict(type='Polygon',coordinates=[[[n.lon,n.lat] for n in w.nodes]])))
print(len(features))
json.dump(dict(type='FeatureCollection',features=features),open('buildings.json','w'),separators=(',',':'))
