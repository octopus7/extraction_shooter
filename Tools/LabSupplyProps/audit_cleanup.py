"""Cross-check the saved set. Pass a Git revision to require identical UE packages."""
from pathlib import Path
import hashlib
import json
import re
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'TunaSweeper/SourceArt/Environment/LabSupplyProps'
CONTENT = ROOT / 'TunaSweeper/Content/Environment/LabSupplyProps'
TOOLS = Path(__file__).parent


def git(*args):
    return subprocess.check_output(['git', '--no-optional-locks', *args], cwd=ROOT)


def read(stem):
    return json.loads((OUT / (stem + '.json')).read_text(encoding='utf-8-sig'))


def index(report):
    rows = {entry['name']: entry for entry in report['assets']}
    assert len(rows) == len(report['assets']) == 12
    return rows


retired = ['import_unreal_once.py', 'import_once_driver.py', 'build_map_once.py', 'capture_once.py']
assert all(not (TOOLS / name).exists() for name in retired)
runner = (TOOLS / 'run_unreal.ps1').read_text(encoding='utf-8-sig')
assert not any(x in runner for x in ('Import', 'MapBuild', 'Capture', 'once.py'))

manifest = read('model_manifest')
source = read('source_validation')
imports = read('unreal_import_validation')
reload = read('unreal_reload_validation')
level = read('unreal_map_reload_validation')
photos = read('unreal_capture_validation')
assert source['passed'] and not source['failures']
for report in (imports, reload, level, photos):
    assert report['passed'] and report['process_exit'] == 0, report.get('error')
assert imports['assets'] == reload['assets']
assert imports['engine'] == reload['engine'] == photos['engine']
assert imports['unchanged_pivots_and_extents'] and imports['unchanged_sample_placements']
assets, blender, unreal = map(index, (manifest, source, reload))
assert assets.keys() == blender.keys() == unreal.keys()
assert set(assets) == {p.stem for p in (OUT / 'Models').glob('*.fbx')}
assert set(assets) == {p.stem for p in (CONTENT / 'Meshes').glob('*.uasset')}
for name, entry in assets.items():
    b, u = blender[name], unreal[name]
    assert entry['triangles'] == b['source']['triangles'] == b['fbx_reload']['triangles'] == u['triangles'], name
    assert len(entry['collision_boxes']) == b['collision_boxes'] == u['collision_boxes'], name
    assert entry['material_slots'] == u['material_slots'] == 1, name
    assert (OUT / 'Previews' / ('Model_' + entry['key'] + '.png')).is_file()
assert manifest['unique_triangles'] == source['total_unique_asset_triangles'] == reload['total_unique_mesh_triangles']
assert level['sample_totals'] == manifest['sample_totals']
assert level['project_camera'] == manifest['camera']
assert len(level['simple_collision_traces']) == 17
assert all(t['blocking_hit'] == t['expected'] for t in level['simple_collision_traces'])
assert len(level['camera_route_visibility']) == 48
assert not any(t['occluded'] for t in level['camera_route_visibility'])
assert set(photos['captures']) == {f'LSP_{g}_{c}Camera' for g in ('Lab','Warehouse') for c in ('Game','Oblique')}
for label in photos['captures']:
    with (OUT / 'Previews' / ('UE_' + label + '.png')).open('rb') as png:
        assert list(struct.unpack('>II', png.read(24)[16:24])) == photos['resolution']

revision = sys.argv[1] if len(sys.argv) > 1 else None
packages = sorted(p for p in CONTENT.rglob('*') if p.suffix in ('.uasset', '.umap'))
paths = [p.relative_to(ROOT).as_posix() for p in packages]
tracked = git('ls-tree', '-r', '--name-only', revision or 'HEAD', '--', CONTENT.relative_to(ROOT).as_posix())
assert len(packages) == 15 and set(tracked.decode().splitlines()) == set(paths)
verified = []
for path, package in zip(paths, packages):
    data = package.read_bytes()
    if revision or package.parent.name != 'Meshes':
        assert data == git('show', f'{revision or "HEAD"}:{path}'), path
    verified.append({'path': path, 'sha256': hashlib.sha256(data).hexdigest()})

base = ['Tools/ModularInteriorPreview', 'TunaSweeper/SourceArt/Environment/ModularInteriorPreview',
        'TunaSweeper/Content/Environment/ModularInteriorPreview']
assert not git('diff', '--name-only', 'HEAD', '--', *base, str(OUT / 'Textures'), str(OUT / 'References'))
review = (OUT / 'Review.html').read_text(encoding='utf-8')
links = [p for p in re.findall(r'(?:src|href)="([^"]+)"', review) if not p.startswith(('#','http'))]
assert all((OUT / path).is_file() for path in links), [p for p in links if not (OUT / p).is_file()]
assert all(p.relative_to(OUT).as_posix() in links for p in (OUT / 'Previews').glob('*.png'))
assert f"{manifest['unique_triangles']:,}삼각형" in review
report = {
    'passed': True, 'runtime_packages': verified, 'identical_package_revision': revision,
    'map_material_texture_match_git': True, 'base_and_reference_files_unchanged': True,
    'meshes_cross_checked': len(assets), 'triangles': manifest['unique_triangles'],
    'collision_boxes': source['total_collision_boxes'], 'review_links_checked': len(links),
    'removed_generators': retired, 'startup_generation_entry_points': False,
}
(OUT / 'cleanup_validation.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('LSP_CLEANUP_PASSED', len(packages), len(links))
