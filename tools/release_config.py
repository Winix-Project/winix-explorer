# SPDX-License-Identifier: GPL-3.0-or-later
"""Shared release identity and validation policy for builders and release checks."""
from datetime import date
import hashlib
import json
from pathlib import Path
import re
import textwrap
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent.parent
METAINFO = Path('changes/additions/packaging/debian/org.winix.Explorer.metainfo.xml')


def product_metadata(root=ROOT, *, metainfo=None):
    """Read the permanent product identity and English description from AppStream."""
    component = ET.parse(metainfo or root / METAINFO).getroot()
    fields = {'id': 'id', 'name': 'name', 'developer': 'developer/name',
              'license': 'project_license', 'summary': 'summary', 'package': 'pkgname',
              'desktop_id': 'launchable[@type="desktop-id"]'}
    result = {}
    for key, path in fields.items():
        value = component.findtext(path, '').strip()
        if not value or '\n' in value or '\r' in value:
            raise ValueError('Missing or multiline product metadata: ' + key)
        result[key] = value
    if not re.fullmatch(r'[a-z0-9][a-z0-9+.-]+', result['package']):
        raise ValueError('Invalid Debian package name in product metadata')
    description = component.find('description')
    if description is None or not len(description) or any(item.tag != 'p' for item in description):
        raise ValueError('The English product description must contain paragraphs')
    result['description'] = [' '.join(''.join(item.itertext()).split()) for item in description]
    if any(not item for item in result['description']):
        raise ValueError('The product description contains an empty paragraph')
    return result


def debian_description(metadata):
    """Debian control value, including its required continuation/paragraph syntax."""
    paragraphs = ['\n'.join(' ' + line for line in textwrap.wrap(item, width=78))
                  for item in metadata['description']]
    return metadata['summary'] + '\n' + '\n .\n'.join(paragraphs) + '\n'


def rpm_description(metadata):
    return '\n\n'.join(textwrap.fill(p, width=78) for p in metadata['description'])


def maintainer_parameters(previous=None):
    import os
    values = {'DEBFULLNAME': product_metadata()['developer'], 'DEBEMAIL': 'abrt2551@gmail.com'}
    values.update(previous or {})
    values.update({key: os.environ[key] for key in values if key in os.environ})
    if any(not value.strip() or '\n' in value or '\r' in value for value in values.values()):
        raise ValueError('Maintainer name/email must be nonempty single-line values')
    if '@' not in values['DEBEMAIL']:
        raise ValueError('DEBEMAIL must contain an email address')
    return values


def identity(root=ROOT):
    release = ET.parse(root / METAINFO).find('./releases/release')
    if release is None:
        raise ValueError('AppStream must contain a current release')
    version, released = release.get('version', ''), release.get('date', '')
    if not re.fullmatch(r'(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)', version):
        raise ValueError('The application release version must be MAJOR.MINOR.PATCH')
    if date.fromisoformat(released).isoformat() != released:
        raise ValueError('The release date must be YYYY-MM-DD')
    return {'version': version, 'date': released, 'type': release.get('type', 'stable')}


def policy(root=ROOT):
    value = json.loads((root / 'tools/release-policy.json').read_text())
    if value.get('schema') != 1 or value.get('distribution') != '13' or value.get('architecture') != 'amd64':
        raise ValueError('Unsupported release policy schema or target')
    for component in ('host', 'this-pc', 'explorer-experience', 'winixpreview'):
        tests = value['tests'][component]
        if not tests or len(tests) != len(set(tests)) or any(not re.fullmatch(r'[a-zA-Z0-9_-]+', x) for x in tests):
            raise ValueError('Invalid or duplicate tests for ' + component)
    return value


def digest(path):
    result = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            result.update(block)
    return result.hexdigest()


def write_json(path, value):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + '.tmp')
    temporary.write_text(json.dumps(value, indent=2, sort_keys=True) + '\n')
    temporary.replace(path)


def debian_version(release=None):
    """Encode the public Beta channel without changing the product version."""
    release = release or identity()
    return release['version'] + ('~beta' if release['type'] == 'development' else '')


def project_urls(root=ROOT):
    component = ET.parse(root / METAINFO).getroot()
    return {node.get('type'): node.text for node in component.findall('url')}
