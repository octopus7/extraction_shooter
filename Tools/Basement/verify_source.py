"""Open the editable kits and check their exported counterparts without saving assets."""
import bpy,bmesh,json,math,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]/'TunaSweeper/SourceArt/Environment/Basement'
m=json.loads((ROOT/'layout_manifest.json').read_text());report=[]
kit_counts={}
for kit in ('Gallery','Stations','Outfit','Hub'):
    folder=ROOT/'Pelagic'/kit
    specs=json.loads((folder/'manifest.json').read_text())['assets']
    bpy.ops.wm.open_mainfile(filepath=str(folder/(kit+'.blend')))
    preview={obj.object.data.name for obj in bpy.context.evaluated_depsgraph_get().object_instances if obj.object.type=='MESH'}
    for name,spec in specs.items():
        exported=folder/'Models'/(name+'.glb')
        assert hashlib.sha256(exported.read_bytes()).hexdigest()==spec['sha256'],name
        obj=bpy.data.objects[name]
        assert obj.data.name in preview,(kit,name,'missing preview')
        assert obj.location.length<1e-5 and all(abs(s-1)<1e-5 for s in obj.scale),name
        assert obj.data.color_attributes and obj.data.uv_layers,name
        obj.data.calc_loop_triangles()
        assert len(obj.data.loop_triangles)==spec['triangles'],name
        assert all(t.area>0 for t in obj.data.loop_triangles),name
    kit_counts[kit]=len(specs)
assert set(specs)==set(m['assets'])
for name,meta in m['assets'].items():
    o=bpy.data.objects[name];bm=bmesh.new();bm.from_mesh(o.data)
    assert all(e.is_manifold for e in bm.edges),name
    volume=bm.calc_volume(signed=True);assert volume>0,name
    bm.free();assert len(o.data.uv_layers)==2
    assert min(p.area for p in o.data.polygons)>1e-7
    if name.startswith('SM_Basement_Corner'):
        assert meta['corner_segments']==3
        # Check the four 30-degree stations on the inside arc independently
        # of the number of vertices in the enamel bands and bevels.
        sign=1 if name.endswith('Convex') else -1
        for index in range(4):
            angle=math.radians(-90+index*30)
            x=-.4+.4*math.cos(angle)
            y=sign*(.4+.4*math.sin(angle))
            assert min(math.hypot(v.co.x-x,v.co.y-y) for v in o.data.vertices)<1e-5,(name,index)
    report.append({'name':name,'closed_manifold':True,'positive_volume_m3':volume,'uv_channels':2,'triangles':meta['triangles']})
assert len({i['id'] for i in m['instances']})==len(m['instances'])
assert m['range_origin_m'][1]-5.8==m['range_entrance_m'][1]
assert len([i for i in m['instances'] if 'EndCap' in i['asset']])==3
assert len({i['asset'] for i in m['instances'] if i['asset'].startswith('SM_Basement_Corner')})==2
assert all(i['scale'][2]==1 for i in m['instances'])
for i in m['instances']:
    x,y,z=i['location_m']
    if i['asset'].startswith('SM_Basement_Wall') and abs(x)<=3.20001 and abs(y)<=3.20001:
        assert i['zone']=='LadderHub',i['id']
(ROOT/'source_validation.json').write_text(json.dumps({'passed':True,'source_meshes':kit_counts,'assets':report,'placements':len(m['instances']),'connectors':3,'range_join_gap_cm':0,'corner_segments':3},indent=2))
print('BASEMENT_SOURCE_VALIDATED')
