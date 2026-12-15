import json
from pathlib import Path
m=Path('../macos27')
manifest=json.loads((m/'runtime/payload/embed/manifest.json').read_text())
db={item['path']:item for item in manifest['files']}
files=[json.loads(l) for l in Path('private/26B131.jsonl').read_text().splitlines()]
for item in files:
    name=item['path']
    if '/ov/sys/' not in name:continue
    rel=name.split('/ov/sys/')[1]
    orig=next(i for i in files if i['path']==str(m/'root/new'/rel))
    meta=db.get(rel,{})
    print(rel, 'source match',orig['sha256']==meta.get('source_sha256'),'stub result match',item['sha256']==meta.get('result_sha256'),'same file',orig['sha256']==item['sha256'])
print('cache UUID match',next(d['uuid'] for d in files if d.get('format')=='dyld cache').replace('-','').upper()==manifest['x86_cache_uuid'])
