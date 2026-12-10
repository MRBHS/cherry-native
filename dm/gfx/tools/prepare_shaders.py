"""Keep full Prepare translation results in the app cache, keyed by their build inputs."""
import collections
import hashlib
import json
import mmap
import os
import re
from pathlib import Path
import runpy
import shutil
import struct
import sys
import zipfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import dmsh_chain
import shader_split as split

BUILD = HERE / 'vk_android_build.py'


def digest(data):
    return hashlib.sha256(data).hexdigest()


def signature(items):
    return digest(json.dumps(items, separators=(',', ':'), sort_keys=True).encode())


def file_hash(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def tool_id(apk):
    # The library version in dmsh_chain_vk.h stands for DMSH_CHAIN's files and the vk tools: vk_android_build.py stops unless the header holds the version they make,
    # and a change vk_android_same.tsv shows byte-identical keeps that version, so it keeps these results too (until 2026-11-29 the files' bytes: a memory fix to
    # vk_android_build.py threw away Metroid Prime 4's 259,989 translations, ~4 h on the Thor). shader_split.py reaches a translation only through the package
    # records and their keys, which dependencies() hashes per record
    files = [HERE.parent / 'nvn/dmsh_chain_vk.h', Path(__file__)]
    binaries = []
    if apk:
        if (os.environ.get('XLATE'), os.environ.get('SPIRV_VAL')) != ('libdmsh_xlate.so', 'libSPIRV-Tools-shared.so'):
            return None
        with zipfile.ZipFile(apk) as z:
            for name in ('assets/pack/python.zip', 'lib/arm64-v8a/libpython3.14.so',
                         'lib/arm64-v8a/libdmsh_xlate.so', 'lib/arm64-v8a/libSPIRV-Tools-shared.so'):
                with z.open(name) as f:
                    binaries.append(hashlib.file_digest(f, 'sha256').hexdigest())
    else:
        # The desktop proof uses the pinned executable bundle and the selected .NET runtime.
        runtime = Path(os.environ.get('DOTNET_ROOT', '')) / 'shared/Microsoft.NETCore.App'
        validator = os.environ.get('SPIRV_VAL') or shutil.which('spirv-val')
        if os.environ.get('XLATE') or not runtime.is_dir() or not validator: return None
        files.extend(p for p in sorted(Path(dmsh_chain.XLATE_DIR).iterdir()) if p.is_file())
        files.append(Path(validator))
        binaries.extend(sorted(p.name for p in runtime.iterdir()))
    return signature([sys.version, sys.platform, split.zstd_mod().zstd_version, binaries, [file_hash(f) for f in files],
                      dmsh_chain.options(), os.environ.get('DMSH_VK_RAW')])


def record_hashes(pkg, rows):
    # Certify the exact record, including control bytes masked out of the lookup key.
    # If a package is numbered differently, leave location discovery to the normal builder.
    records = {}
    for path in sorted(pkg.glob('*.bin')):
        if not path.stat().st_size: continue
        with path.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
            # Same delimiters as the builder's record_index, including an empty record's header.
            starts = [m.start() for m in re.finditer(b'BTCDBTCD', data)]
            for i, (a, b) in enumerate(zip(starts, starts[1:] + [len(data)])):
                row = rows.get((path.name, i))
                if not row or not 0x38 < b - a <= 16 << 20: continue
                nc, nb = struct.unpack_from('<II', data, a + 0x28)
                if nc < 0x24 or 0x38 + nb + nc != b - a: continue
                code = a + 0x38
                if split.skey(data[code + nb:b], data[code:code + nb]) == row[3]:
                    records[row[3]] = signature([row, digest(data[a:b])])
    return records


def dependencies(pkg, producer):
    g = split.GAME
    rows, seen = {}, set()
    for line in g.table('shader_map.tsv').read_text().splitlines():
        c = line.split('\t')
        if len(c) > 4 and c[0].endswith('.bin') and c[3] not in seen:
            seen.add(c[3])
            rows[c[0], int(c[1])] = c
    records = record_hashes(pkg, rows)
    common = [producer, g.id, digest(dmsh_chain.profile_rows(g))]
    pairs, vertices, mesh = (collections.defaultdict(set) for _ in range(3))
    facts, mesh_pairs, dual = {}, {}, set()
    for table in dmsh_chain.INPUT_TABLES:
        if table == 'shader_map.tsv': continue
        p = g.table(table)
        if table == 'pso_pairs.tsv' and not p.exists(): p = pkg.parent / table
        if table == 'shader_facts.tsv' and p.is_file():
            for line in p.read_text().splitlines():
                if not line.strip() or line.startswith('#'): continue
                key, data = line.split('\t', 1)
                facts[key] = digest(data.encode())
                fact = json.loads(data)
                mesh_pairs[key] = fact.get('pair', ()) if fact.get('mesh') else ()
        elif table == 'dual_want.tsv' and p.is_file():
            dual = {line.split()[0] for line in p.read_text().splitlines() if line.strip() and not line.lstrip().startswith('#')}
        elif p.is_file() and table in ('shader_pairs.tsv', 'pso_pairs.tsv'):
            for line in p.read_text().splitlines():
                if line.strip() and not line.startswith('#'):
                    vs, ps = line.split()
                    pairs[vs].add(ps)
                    vertices[ps].add(vs)
        else: common.append((table, file_hash(p) if p.is_file() else None))
    for key, partners in mesh_pairs.items():
        for pixel in partners: mesh[pixel].add((key, facts[key]))
    common = signature(common)
    records = {k: signature([common, rec, facts.get(k), k in dual, sorted(mesh[k]), bool(vertices[k])])
               for k, rec in records.items()}
    pairs = {v: ps & seen for v, ps in pairs.items()}
    proofs = {}
    for key, record in records.items():
        pixels = sorted(pairs.get(key, ()))
        if all(p in records for p in pixels):
            proofs[key] = signature([record, [records[p] for p in pixels]])
    return proofs, pairs


def atomic_write(path, body):
    tmp = path.with_suffix('.tmp')
    with tmp.open('wb') as f:
        f.write(body)
        f.flush()
        os.fsync(f.fileno())
    tmp.replace(path)


def retained_results(folder, proofs, pairs, inputs):
    marker = folder / 'proofs.json'
    try: old = json.loads(marker.read_bytes())
    except (FileNotFoundError, ValueError): old = {}
    paths = {p.stem: p for p in folder.glob('*.r')}
    kept, retag = set(), {}
    checksums = old.get('results')
    for key, path in paths.items():
        if key not in proofs or old.get('keys', {}).get(key) != proofs[key]: continue
        if checksums is not None and checksums.get(key) != file_hash(path): continue
        with path.open('rb') as f:
            pre = f.read(12)
            if len(pre) != 12 or pre[:8] != b'DMVKRES1': continue
            n = int.from_bytes(pre[8:], 'little')
            if n > 1 << 20: continue
            try:
                h = json.loads(f.read(n))
                if (h['inputs'] == old.get('inputs') and h['key'] == key and h['st'] == 'ok' and not h.get('reused')
                        and f.tell() + sum(m[2] for m in h['modules']) == os.fstat(f.fileno()).st_size):
                    kept.add(key)
                    if h['inputs'] != inputs: retag[key] = (h, f.tell())
            except (ValueError, KeyError, TypeError, IndexError): pass
    # A previous failed pixel shader may succeed on Retry and change vertex output padding.
    kept = {k for k in kept if pairs.get(k, set()) <= kept}
    for k in paths.keys() - kept: paths[k].unlink()
    for k in kept & retag.keys():
        h, offset = retag[k]
        h['inputs'] = inputs
        head = json.dumps(h, separators=(',', ':')).encode()
        tmp = paths[k].with_suffix('.tmp')
        with paths[k].open('rb') as src, tmp.open('wb') as dst:
            src.seek(offset)
            dst.write(b'DMVKRES1' + struct.pack('<I', len(head)) + head)
            shutil.copyfileobj(src, dst)
            dst.flush()
            os.fsync(dst.fileno())
        tmp.replace(paths[k])
    # Old results are gone before the new generation can publish its first .r by rename.
    atomic_write(marker, json.dumps({'inputs': inputs, 'keys': proofs}, separators=(',', ':')).encode())
    fd = os.open(folder, os.O_RDONLY)
    try: os.fsync(fd)
    finally: os.close(fd)
    return len(kept)


def main():
    cache, apk = sys.argv[1:3]
    sys.argv = [str(BUILD), *sys.argv[3:]]
    if not cache:
        os.environ['DMSH_VK_DELTA_FROM'] = os.devnull
        runpy.run_path(str(BUILD), run_name='__main__')
        return
    try: producer = tool_id(apk)
    except (FileNotFoundError, KeyError, zipfile.BadZipFile): producer = None
    if not producer:
        print('Prepare: tool fingerprint unavailable, using the job result folder', flush=True)
        runpy.run_path(str(BUILD), run_name='__main__')
        return
    folder = Path(cache)
    folder.mkdir(parents=True, exist_ok=True)
    proofs, pairs = dependencies(Path(sys.argv[3]), producer)
    inputs = dmsh_chain.inputs(split.GAME)
    n = retained_results(folder, proofs, pairs, inputs)
    print(f'Prepare: {n} translation results with matching inputs', flush=True)
    os.environ['DMSH_VK_RESULTS'] = str(folder)
    built = runpy.run_path(str(BUILD), run_name='__main__')
    if folder.exists():
        # The published library already supplies entries whose hashes the profile certifies.
        manifest = (built['MANIFEST'] or {}).get('hashes', {})
        checksums = {}
        for p in folder.glob('*.r'):
            key = p.stem
            if key not in proofs or key not in built['_hashes'] or manifest.get(key) == built['_hashes'][key]:
                p.unlink()
            else: checksums[key] = file_hash(p)
        atomic_write(folder / 'proofs.json', json.dumps({'inputs': inputs, 'keys': proofs, 'results': checksums},
                                                       separators=(',', ':')).encode())


if __name__ == '__main__':
    main()
