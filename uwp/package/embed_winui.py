"""Embed the official WinUI 2 NuGet runtime with app-local activation/resources."""
import argparse
import collections
import copy
import io
import json
from pathlib import Path
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile

p = argparse.ArgumentParser()
p.add_argument('layout', type=Path)
p.add_argument('nuget', type=Path)
p.add_argument('makepri', type=Path)
a = p.parse_args()
ns = 'http://schemas.microsoft.com/appx/manifest/foundation/windows10'
ET.register_namespace('', ns)
ET.register_namespace('uap', 'http://schemas.microsoft.com/appx/manifest/uap/windows10')
ET.register_namespace('rescap', ns + '/restrictedcapabilities')
q = lambda name: '{' + ns + '}' + name
manifest_path = a.layout / 'AppxManifest.xml'
manifest = ET.parse(manifest_path)
root = manifest.getroot()
identity = root.find(q('Identity')).get('Name')

def run(*args):
    r = subprocess.run([str(a.makepri), *map(str, args)], capture_output=True)
    if r.returncode:
        raise RuntimeError(r.stdout.decode('utf-16le', errors='replace') + r.stderr.decode(errors='replace'))

def inventory(path):
    tree = ET.parse(path)
    resources = {}
    for node in tree.iter('NamedResource'):
        key = node.get('uri').split('/', 3)[-1]
        candidates = []
        for c in node.findall('Candidate'):
            qualifiers = tuple(sorted(tuple(sorted(x.attrib.items())) for x in c.findall('QualifierSet/Qualifier')))
            value = c.find('Value')
            embedded = c.find('Base64Value')
            candidates.append((c.get('type'), qualifiers, value.text if value is not None else None,
                               embedded.text if embedded is not None else None))
        resources[key] = collections.Counter(candidates)
    return tree, resources

with zipfile.ZipFile(a.nuget) as nuget, tempfile.TemporaryDirectory(prefix='winui-pri-') as temp:
    temp = Path(temp)
    with zipfile.ZipFile(io.BytesIO(nuget.read('tools/AppX/x64/Release/Microsoft.UI.Xaml.2.8.appx'))) as runtime:
        framework = ET.fromstring(runtime.read('AppxManifest.xml'))
        assert framework.find(q('Identity')).get('ProcessorArchitecture') == 'x64'
        for name in runtime.namelist():
            if name in ('Microsoft.UI.Xaml.dll', 'Microsoft.UI.Xaml.winmd') or name.startswith('Microsoft.UI.Xaml/Assets/'):
                target = a.layout / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(runtime.read(name))
        (temp / 'resources.pri').write_bytes(runtime.read('resources.pri'))
    (a.layout / 'WinUI-LICENSE.txt').write_bytes(nuget.read('license.txt'))
    extensions = copy.deepcopy(framework.find(q('Extensions')))
    # These pseudo classes select framework URI lookup. App-local WinUI must
    # instead use the main application's resource map and ms-appx:/// paths.
    for server in extensions.iter(q('InProcessServer')):
        for cls in list(server):
            if cls.get('ActivatableClassId', '').endswith(('FrameworkPackageDetector', 'CBSPackageDetector')):
                server.remove(cls)
    for extension in list(extensions):
        if not list(extension.iter(q('ActivatableClass'))):
            extensions.remove(extension)
    caps = root.find(q('Capabilities'))
    root.insert(list(root).index(caps), extensions)
    for dep in list(root.find(q('Dependencies'))):
        if dep.tag == q('PackageDependency'):
            if dep.get('Name') != 'Microsoft.UI.Xaml.2.8':
                raise RuntimeError('Unexpected external dependency: ' + dep.get('Name'))
            root.find(q('Dependencies')).remove(dep)
    manifest.write(manifest_path, encoding='utf-8', xml_declaration=True)
    config = temp / 'config.xml'
    config.write_text('<resources targetOsVersion="10.0.0" majorVersion="1"><index root="." startIndexAt="resources.pri"><indexer-config type="PRI"/></index></resources>')
    run('new', '/pr', temp, '/cf', config, '/in', identity, '/of', a.layout / 'resources.pri', '/o')
    run('dump', '/if', temp / 'resources.pri', '/of', temp / 'before.xml', '/dt', 'detailed', '/o')
    run('dump', '/if', a.layout / 'resources.pri', '/of', temp / 'after.xml', '/dt', 'detailed', '/o')
    before, original = inventory(temp / 'before.xml')
    after, merged = inventory(temp / 'after.xml')
    assert original and original == merged, 'WinUI resource candidates changed during merging'
    assert after.find('ResourceMap').get('name') == identity
    report = dict(resource_map=identity, named_resources=len(merged),
                  candidates=sum(sum(c.values()) for c in merged.values()),
                  embedded_resources=len(list(after.iter('Base64Value'))),
                  activatable_classes=len(list(extensions.iter(q('ActivatableClass')))),
                  external_package_dependencies=0)
    (a.layout.parent / (a.layout.name + '-winui.json')).write_text(json.dumps(report, indent=2))
    print('WINUI_APP_LOCAL_PASS:', json.dumps(report))
