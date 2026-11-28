#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check exactly the proposed public source, without reading ignored private data."""
import argparse
import hashlib
import json
import lzma
from pathlib import Path
import posixpath
import re
import struct
import urllib.parse
import xml.etree.ElementTree as ET
import zipfile

from public_source import inventory, private

ROOT = Path(__file__).resolve().parent.parent
TEMPLATES = {f'context-menu/src/templates/blank.{suffix}' for suffix in ('docx', 'xlsx', 'pptx')}
MEDIA = {'.png', '.jpg', '.jpeg', '.gif', '.webp', '.bmp', '.tiff', '.tif', '.avif', '.heic', '.heif',
         '.mp4', '.mov', '.mkv', '.webm', '.avi', '.mp3', '.wav', '.flac', '.ogg', '.m4a', '.pdf', '.docx', '.xlsx', '.pptx'}
# Unmodified upstream source, including its original notices and test material.
# Other binary archives remain forbidden; updates require an explicit new digest.
SOURCE_ARCHIVES = {
    'winixpreview/vendor/bubblewrap/bubblewrap-0.13.1.tar.xz':
        '0e85c8702248b8dd64144f594147553650cdd0e4c951690345faace79c217c4d',
}
SECRET_PATTERNS = {
    'GitHub token': rb'\b(?:gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,})\b',
    'private key': rb'-----BEGIN (?:OPENSSH |RSA |EC |DSA |ENCRYPTED )?PRIVATE KEY-----',
    'AWS access ID': rb'\b(?:AKIA|ASIA)[A-Z0-9]{16}\b',
    'API key': rb'\bsk-(?:proj-|svcacct-)?[A-Za-z0-9_-]{40,}\b',
}

def heading_ids(text):
    seen, result = {}, set()
    for heading in re.findall(r'^#{1,6}\s+(.+?)\s*#*$', text, re.MULTILINE):
        label = re.sub(r'<[^>]+>', '', heading)
        label = re.sub(r'[^\w -]', '', label.lower()).replace(' ', '-')
        count = seen.get(label, 0)
        seen[label] = count + 1
        result.add(label + (('-' + str(count)) if count else ''))
    return result

def png_metadata_errors(data):
    """Reject private metadata and malformed/trailing data in reviewed screenshots."""
    if not data.startswith(b'\x89PNG\r\n\x1a\n'):
        return ['invalid PNG screenshot']
    errors, offset = [], 8
    while offset + 12 <= len(data):
        length = struct.unpack('>I', data[offset:offset + 4])[0]
        kind = data[offset + 4:offset + 8]
        end = offset + 12 + length
        if end > len(data):
            return errors + ['malformed PNG screenshot']
        if kind in (b'eXIf', b'tEXt', b'iTXt', b'zTXt'):
            errors.append('unreviewed PNG metadata')
        if kind == b'IEND':
            return errors + (['trailing PNG screenshot data'] if end != len(data) else [])
        offset = end
    return errors + ['missing PNG screenshot end']

def jpeg_metadata_errors(data):
    """Check the marker structure and reject private JPEG metadata without decoding."""
    if not data.startswith(b'\xff\xd8') or not data.endswith(b'\xff\xd9'):
        return ['invalid or truncated JPEG screenshot']
    errors, offset = [], 2
    while offset < len(data):
        if data[offset] != 0xff:
            return errors + ['malformed JPEG screenshot header']
        while offset < len(data) and data[offset] == 0xff:
            offset += 1
        if offset + 3 > len(data):
            return errors + ['truncated JPEG screenshot header']
        marker = data[offset]
        offset += 1
        length = struct.unpack('>H', data[offset:offset + 2])[0]
        if length < 2 or offset + length > len(data):
            return errors + ['malformed JPEG screenshot segment']
        payload = data[offset + 2:offset + length]
        if marker == 0xfe or (0xe0 <= marker <= 0xef and not (
                (marker == 0xe0 and payload.startswith((b'JFIF\0', b'JFXX\0')))
                or (marker == 0xe2 and payload.startswith(b'ICC_PROFILE\0'))
                or (marker == 0xee and payload.startswith(b'Adobe')))):
            errors.append('unreviewed JPEG metadata')
        if marker == 0xda:
            return errors
        offset += length
    return errors + ['missing JPEG screenshot scan']

def check(root):
    names = inventory(root)
    public = set(names)
    errors, approved_media, approved_screenshots = [], [], []
    texts = {}
    approval_path = root / 'tools/approved-artwork.json'
    approvals = json.loads(approval_path.read_text()) if approval_path.is_file() else {}
    approved_svg = approvals.get('embedded_svg_icons', {})
    for name in names:
        # Reject by name before inspecting the protected Word artifact.
        if private(name):
            errors.append(f'{name}: local-only file proposed for publication')
            continue
        p = root / name
        if p.is_symlink():
            errors.append(f'{name}: source exports must not follow symlinks')
            continue
        suffix = p.suffix.lower()
        icon = bool(re.fullmatch(r'changes/additions/assets/branding/(16|22|24|32|48|64|128|256|512)-apps-org\.winix\.Explorer\.png', name))
        screenshot = bool(re.fullmatch(r'docs/images/screenshots/[a-z0-9][a-z0-9-]*\.(?:png|jpg)', name))
        if suffix in MEDIA and not icon and not screenshot and name not in TEMPLATES:
            errors.append(f'{name}: unapproved media or document')
            continue
        if name in TEMPLATES:
            approved_media.append(name)
            if approvals.get('empty_office_templates', {}).get(name) != hashlib.sha256(p.read_bytes()).hexdigest():
                errors.append(f'{name}: empty-template content requires a matching review digest')
            try:
                with zipfile.ZipFile(p) as z:
                    if any('/media/' in part for part in z.namelist()): errors.append(f'{name}: template contains embedded media')
                    if 'docProps/core.xml' in z.namelist():
                        for node in ET.fromstring(z.read('docProps/core.xml')).iter():
                            if node.tag.rsplit('}', 1)[-1] in ('creator', 'lastModifiedBy') and (node.text or '').strip() not in ('', 'Walnut Exporter'):
                                errors.append(f'{name}: personal or unreviewed author metadata')
                    for part in z.namelist():
                        if part.endswith('.rels') and b'TargetMode="External"' in z.read(part):
                            errors.append(f'{name}: external template relationship')
            except (zipfile.BadZipFile, ET.ParseError): errors.append(f'{name}: invalid Office template')
            continue
        data = p.read_bytes()
        if screenshot:
            if approvals.get('readme_screenshots', {}).get(name) != hashlib.sha256(data).hexdigest():
                errors.append(f'{name}: screenshot requires a matching privacy-review digest')
            metadata_check = png_metadata_errors if suffix == '.png' else jpeg_metadata_errors
            errors.extend(f'{name}: {error}' for error in metadata_check(data))
            approved_screenshots.append(name)
            continue
        if name in SOURCE_ARCHIVES:
            if hashlib.sha256(data).hexdigest() != SOURCE_ARCHIVES[name]:
                errors.append(f'{name}: upstream source archive checksum mismatch')
            continue
        if icon:
            approved_media.append(name)
            if approvals.get('raster_icons', {}).get(name) != hashlib.sha256(data).hexdigest():
                errors.append(f'{name}: raster icon requires a matching artwork-review digest')
            if not data.startswith(b'\x89PNG\r\n\x1a\n'): errors.append(f'{name}: invalid PNG icon')
            offset = 8
            while offset + 12 <= len(data):
                length = struct.unpack('>I', data[offset:offset + 4])[0]
                kind = data[offset + 4:offset + 8]
                if kind in (b'eXIf', b'tEXt', b'iTXt', b'zTXt'): errors.append(f'{name}: unreviewed PNG metadata')
                offset += 12 + length
            continue
        if name.endswith('.patch.xz'):
            data = lzma.decompress(data)
            blocks = [b'diff --git ' + block for block in data.split(b'diff --git ')[1:]
                      if b'\nGIT binary patch\n' in block]
            binary_digest = hashlib.sha256(b''.join(blocks)).hexdigest()
            if blocks and approvals.get('host_patch_binary_sections_sha256') != binary_digest:
                errors.append(f'{name}: binary patch media requires a matching upstream/media review digest')
        if b'\0' in data[:8000]:
            errors.append(f'{name}: unexpected binary file')
            continue
        for kind, pattern in SECRET_PATTERNS.items():
            if re.search(pattern, data): errors.append(f'{name}: possible {kind}; value withheld')
        if re.search(rb'/(?:home|media)/[A-Za-z0-9_.-]+/', data):
            # Synthetic fixture paths are permitted; personal machine paths are not.
            for match in re.finditer(rb'/(?:home|media)/([A-Za-z0-9_.-]+)/', data):
                upstream_examples = {b'userName', b'Budi', b'Ivan', b'Pedro', b'Pere', b'Peter', b'Yamtar', b'dfaure', b'disk', b'peter'} if name == 'changes/patches/winixexplorer-host.patch.xz' else set()
                if match.group(1) not in {b'user', b'test', b'example', b'runner'} | upstream_examples:
                    errors.append(f'{name}: workstation-specific absolute path')
                    break
        try: text = data.decode('utf-8')
        except UnicodeDecodeError:
            errors.append(f'{name}: unexpected non-UTF-8 source')
            continue
        if suffix == '.svg':
            try:
                svg = ET.fromstring(text)
                tags = {node.tag.rsplit('}', 1)[-1] for node in svg.iter()}
                if tags & {'script', 'foreignObject'}:
                    errors.append(f'{name}: active SVG content is not approved')
                if 'image' in tags and approved_svg.get(name) != hashlib.sha256(data).hexdigest():
                    errors.append(f'{name}: embedded raster requires a matching artwork-review digest')
            except ET.ParseError: errors.append(f'{name}: invalid SVG')
        if suffix == '.md': texts[name] = text
    links_checked = 0
    for name, text in texts.items():
        for match in re.finditer(r'!?\[[^\]\n]*\]\(([^)\n]+)\)', text):
            raw = match.group(1).strip()
            raw = raw[1:raw.index('>')] if raw.startswith('<') and '>' in raw else raw.split(' "', 1)[0]
            if re.match(r'^[a-zA-Z][a-zA-Z0-9+.-]*:', raw): continue
            path, separator, fragment = raw.partition('#')
            raw = urllib.parse.unquote(path)
            if not raw and not fragment: continue
            target = posixpath.normpath(posixpath.join(str(Path(name).parent), raw)) if raw else name
            links_checked += 1
            if target.startswith(('../', '/')) or private(target):
                errors.append(f'{name}: local/private link target {raw}')
            elif target not in public and target != '.' and not any(x.startswith(target.rstrip('/') + '/') for x in names):
                errors.append(f'{name}: unavailable public link target {raw}')
            elif fragment and target in texts and urllib.parse.unquote(fragment) not in heading_ids(texts[target]):
                errors.append(f'{name}: unavailable Markdown heading {target}#{fragment}')
    return {'files_checked': len(names), 'markdown_links_checked': links_checked,
            'approved_raster_icons_and_empty_templates': approved_media,
            'approved_readme_screenshots': approved_screenshots, 'errors': errors}

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--root', type=Path, default=ROOT)
    p.add_argument('--json', type=Path)
    args = p.parse_args()
    report = check(args.root.resolve())
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))
    raise SystemExit(bool(report['errors']))

if __name__ == '__main__': main()
