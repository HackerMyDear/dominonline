"""Import only three authored LOD1 FBXs; preserve all approved LOD0 data."""
from pathlib import Path
import hashlib,json,unreal
ROOT=Path(unreal.Paths.project_dir()).resolve()
OUT=ROOT/'Saved/Validation/FinalLOD1'
FBX=ROOT/'ArtSource/Blender/Exports/Characters/FinalLOD1'
CHAR='/Game/Art/V2/Characters/MainOpponents'
KINDS=('Young','Mature','Elder')
ALLOWED={f'Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_{kind}.uasset' for kind in KINDS}
def protected():
 return {p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for top in ('Content','Source','Config') for p in (ROOT/top).rglob('*') if p.is_file() and p.relative_to(ROOT).as_posix() not in ALLOWED}
def main():
 api={};exec(compile((OUT/'native_lod_audit.py').read_text(),'native_lod_audit.py','exec'),api)
 native_audit=api['audit_mesh']
 before=json.loads((OUT/'native_lod_before.json').read_text())['rows']
 dcc=json.loads((FBX/'final_lod1_manifest.json').read_text())
 assert dcc['blender'].startswith('5.2.1') and dcc['only_lod1_generated'] and dcc['source_files_unchanged']
 guard=protected();skeletal=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
 report={'status':'IN_PROGRESS','only_lod1_imported':True,'lod0_reimported':False,'variants':[]}
 after=[]
 for kind in KINDS:
  mesh=unreal.load_asset(CHAR+'/Meshes/SK_V2_Seated_'+kind)
  assert mesh and skeletal.get_lod_count(mesh)==2
  skeleton=mesh.get_editor_property('skeleton');bounds0=mesh.get_bounds()
  slots=list(mesh.get_editor_property('materials'));names=[str(s.get_editor_property('material_slot_name')) for s in slots]
  mapping={name:slot.get_editor_property('material_interface') for name,slot in zip(names,slots)}
  assert len(names)==5 and mesh.get_editor_property('lod_settings') is None, 'Existing custom LOD configuration expected'
  entry=next(v for v in dcc['variants'] if v['identity']==kind)
  fbx=FBX/f'SK_V2_Seated_{kind}_LOD1.fbx'
  assert hashlib.sha256(fbx.read_bytes()).hexdigest()==entry['fbx_sha256']
  # Preserve the current import settings (normals/tangents, unit scale, colors).
  settings=mesh.get_editor_property('asset_import_data')
  if isinstance(settings,unreal.InterchangeAssetImportData):
   normals=[]
   for pipeline in settings.get_pipelines():
    common=pipeline.get_editor_property('common_meshes_properties')
    normals.append({'recompute_normals':common.get_editor_property('recompute_normals'),'recompute_tangents':common.get_editor_property('recompute_tangents'),'vertex_color':str(common.get_editor_property('vertex_color_import_option'))})
   assert normals and all(not v['recompute_normals'] and not v['recompute_tangents'] for v in normals), normals
   normal_method='Interchange saved pipeline: '+json.dumps(normals)
  else:
   normal_method=str(settings.get_editor_property('normal_import_method'))
   assert 'IMPORT_NORMALS_AND_TANGENTS' in normal_method, normal_method
  assert skeletal.import_lod(mesh,1,str(fbx))==1
  assert mesh.get_editor_property('skeleton')==skeleton and skeletal.get_lod_count(mesh)==2
  current=list(mesh.get_editor_property('materials'))
  assert [str(s.get_editor_property('material_slot_name')) for s in current]==names
  for slot,name in zip(current,names):slot.set_editor_property('material_interface',mapping[name])
  mesh.set_editor_property('materials',current)
  lod0=native_audit(mesh,0);lod1=native_audit(mesh,1)
  old=next(v for v in before if v['mesh']==mesh.get_path_name() and v['lod']==0)
  fingerprint_keys=[k for k in old if k.endswith('_sha256')]
  assert all(lod0[k]==old[k] for k in fingerprint_keys), (kind,'LOD0 rendered data changed',[k for k in fingerprint_keys if lod0[k]!=old[k]])
  assert lod0['triangle_count']==entry['lod0_triangles'] and lod1['triangle_count']==entry['lod1_triangles'], (kind,'Native triangle count mismatch',lod0['triangle_count'],lod1['triangle_count'])
  assert lod0['bone_count']==lod1['bone_count']==101
  assert lod0['material_slots']==lod1['material_slots']==old['material_slots']
  assert lod0['uv_channels']==lod1['uv_channels'] and lod1['has_vertex_colors']
  bounds=mesh.get_bounds()
  assert max(abs(a-b) for a,b in zip((bounds0.box_extent.x,bounds0.box_extent.y,bounds0.box_extent.z),(bounds.box_extent.x,bounds.box_extent.y,bounds.box_extent.z)))<1., (kind,'Scale/orientation/bounds')
  assert unreal.EditorAssetLibrary.save_loaded_asset(mesh,only_if_is_dirty=False)
  after.extend([lod0,lod1]);report['variants'].append({'identity':kind,'native_lod0_triangles':lod0['triangle_count'],'native_lod1_triangles':lod1['triangle_count'],'reduction_percent':100*(1-lod1['triangle_count']/lod0['triangle_count']),'lod0_all_render_fingerprints_exact':True,'skeleton':skeleton.get_path_name(),'bones':101,'slots':names,'materials_preserved':True,'normals':normal_method,'lod_vertices':[skeletal.get_num_verts(mesh,i) for i in (0,1)],'bounds_extent_cm':[bounds.box_extent.x,bounds.box_extent.y,bounds.box_extent.z]})
  (OUT/'import_result.json').write_text(json.dumps(report,indent=2))
 assert protected()==guard, 'Protected source/config/animation/material/map package changed'
 (OUT/'native_lod_after.json').write_text(json.dumps({'native':True,'rows':after},indent=2))
 report['status']='PASS';report['protected_packages_unchanged']=True
 (OUT/'import_result.json').write_text(json.dumps(report,indent=2))
 unreal.log('FINAL_LOD1_IMPORT_PASS '+json.dumps(report))
if __name__=='__main__':main()
