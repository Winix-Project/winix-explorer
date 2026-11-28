#!/usr/bin/env python3
"""Audit active Winix sources for retired product names and paths.

Original upstream names in URLs, credits, Debian inputs and historical evidence
are provenance. Archives, generated builds and the protected Word review are
outside this active-source audit. Migration/audit code names retired identities
only to recognize and remove them.
"""
from pathlib import Path
import argparse,json,re
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--copy',type=Path,default=Path.home()/'WinixCopy')
parser.add_argument('--json',type=Path)
a=parser.parse_args();root=Path(__file__).resolve().parent.parent
retired=re.compile(r'dolphinxplorer|dolphinplus|dolphin\+|openpreview|copyx|(?<!\w)xcopy(?!\w)',re.I)
url=re.compile(r'https?://[^\s<>\"\)]+')
findings=[];accepted=[];checked=0
for base in (root,a.copy,root/'work/source'):
 for p in base.rglob('*'):
  rel=p.relative_to(base)
  if any(x in {'.git','.pc','__pycache__','work','qa'} or x.startswith('build') for x in rel.parts):continue
  if rel.parts[:2]==('docs','evidence'):continue
  if p.is_symlink() or not p.is_file():continue
  if p.name=='COMMAND-REVIEW.docx':continue
  if p.name in {'audit-identity.py','migrate-identity.py','install-system-helpers.py'}:continue
  if retired.search(p.name):findings.append({'file':str(p),'line':0,'text':'retired filename'})
  try:
   data=p.read_bytes()
   if b'\0' in data:continue
   content=data.decode('utf-8')
  except (OSError,UnicodeDecodeError):continue
  checked+=1
  for number,line in enumerate(content.splitlines(),1):
   if not retired.search(line):continue
   reason=None
   if not retired.search(url.sub('',line)):reason='upstream URL'
   elif p.suffix=='.md' and 'evidence/pre-rename-20261121/' in line:reason='retained historical evidence'
   elif 'SPDX-FileCopyrightText' in line or 'Copyright' in line:reason='original attribution'
   entry={'file':str(p),'line':number,'text':line[:350]}
   if reason:entry['reason']=reason;accepted.append(entry)
   else:findings.append(entry)
report={'checkedTextFiles':checked,'unexpected':findings,'provenance':accepted,'protectedArtifact':'context-menu/COMMAND-REVIEW.docx (not inspected or modified)'}
if a.json:a.json.parent.mkdir(parents=True,exist_ok=True);a.json.write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
print(json.dumps({'checkedTextFiles':checked,'unexpected':len(findings),'provenance':len(accepted)}))
for item in findings[:30]:print(f"{item['file']}:{item['line']}: {item['text']}")
raise SystemExit(bool(findings))
