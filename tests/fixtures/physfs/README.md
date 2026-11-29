# PhysicsFS test packs

These are synthetic LO6RS fixtures, not game assets. The base ZIP uses stored
entries and the patch uses deflate. Both contain `assets/a.res` and
`assets/bulk.bin`; the patch changes their contents. Independent nested paths
and an empty file exercise enumeration and fallback. The large entry is 20,000
bytes, larger than the adapter's stream buffer.

They can be reproduced with Python's standard library (not required to run CTest):

```python
from zipfile import ZipFile, ZIP_STORED, ZIP_DEFLATED, ZipInfo

for filename, method, entries in [
    ('000-base.zip', ZIP_STORED, {
        'assets/a.res': '1', 'assets/sub/b.res': '2', 'assets/z.res': '3',
        'assets/empty.res': '', 'assets/bulk.bin': 'x' * 20000}),
    ('020-patch.zip', ZIP_DEFLATED, {
        'assets/a.res': '11', 'assets/sub/c.res': '4',
        'assets/extra.txt': 'not a resource', 'assets/bulk.bin': 'y' * 20000}),
]:
    with ZipFile(filename, 'w') as archive:
        for name, data in entries.items():
            entry = ZipInfo(name)
            entry.compress_type = method
            archive.writestr(entry, data)
```
