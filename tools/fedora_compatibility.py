# SPDX-License-Identifier: GPL-3.0-or-later
"""Reject binaries that accidentally raise the Fedora 41 compatibility floor."""
import re
import subprocess

FFMPEG_41_SONAMES = {'libavcodec': 61, 'libavformat': 61, 'libavutil': 59,
                     'libswscale': 8, 'libswresample': 5}


def inspect_compatibility(binaries, target):
    glibc, qt, ffmpeg = set(), set(), set()
    for path in binaries:
        versions = subprocess.check_output(['readelf', '--version-info', str(path)], text=True)
        dynamic = subprocess.check_output(['readelf', '-d', str(path)], text=True)
        glibc.update(re.findall(r'\bGLIBC_(\d+(?:\.\d+)+)\b', versions))
        qt.update(re.findall(r'\bQt_(6\.\d+(?:\.\d+)*)\b', versions))
        ffmpeg.update(re.findall(r'\[(lib(?:avcodec|avformat|avutil|swscale|swresample)\.so\.\d+)\]', dynamic))
    if target == 41:
        if any(tuple(map(int, value.split('.'))) > (2, 40) for value in glibc):
            raise ValueError('Fedora 41 payload imports a glibc version newer than 2.40')
        if any(tuple(map(int, value.split('.')[:2])) > (6, 8) for value in qt):
            raise ValueError('Fedora 41 payload imports a Qt version newer than 6.8')
        expected = {name + '.so.' + str(abi) for name, abi in FFMPEG_41_SONAMES.items()}
        if ffmpeg != expected:
            raise ValueError('Fedora 41 payload must use the FFmpeg 7 library ABI family: ' + repr(sorted(ffmpeg)))
    version_key = lambda value: tuple(map(int, value.split('.')))
    return {'target_fedora': target, 'glibc_versions': sorted(glibc, key=version_key),
            'qt_versions': sorted(qt, key=version_key), 'ffmpeg_sonames': sorted(ffmpeg)}
