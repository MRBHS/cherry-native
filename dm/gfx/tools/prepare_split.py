"""Full Prepare split. Decode small independent frames ahead of the ordered scan."""
import collections
import functools
import concurrent.futures
import hashlib
import io
import os
from pathlib import Path
import pickle
import runpy
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import shader_split as split

INPUT_LIMIT = 8 << 20
OUTPUT_LIMIT = 16 << 20
CACHE_LIMIT = 256 << 20


@functools.lru_cache(maxsize=8)
def prepared_dictionary(data):
    return split.zstd_mod().ZstdDict(data)


class PrepareScan:
    def __init__(self, threads, width, cache):
        self.threads, self.width = threads, width
        self.cache = cache
        self.hits = self.decoded = 0
        if cache:
            cache.mkdir(parents=True, exist_ok=True)
            self.used = sum(p.stat().st_size for p in cache.iterdir() if p.is_file())
            h = hashlib.sha256(repr((sys.version, split.KEY_SKIP, sorted(split.KEEP) if split.KEEP is not None else None)).encode())
            # Cached BNSH variations read the decoded bytes, source label and these two profile settings.
            for path in (Path(__file__), Path(split.__file__)):
                h.update(hashlib.sha256(Path(path).read_bytes()).digest())
            self.tools = h.digest()

    def decode(self, data, dictionary):
        zstd = split.zstd_mod()
        try:
            decoder = zstd.ZstdDecompressor(zstd_dict=prepared_dictionary(dictionary) if dictionary else None,
                                            options={zstd.DecompressionParameter.window_log_max: 24})
            raw = decoder.decompress(data, max_length=OUTPUT_LIMIT + 1)
        except zstd.ZstdError:
            return None
        if decoder.eof and not decoder.unused_data and len(raw) <= OUTPUT_LIMIT:
            return raw

    def submit(self, job):
        # Mounted files and archive jobs belong to the calling thread. Workers receive only bytes.
        if not self.threads or len(job) != 2 or not job[0].lower().endswith(('.zs', '.zst')):
            return None
        try:
            with split.open(job[0], 'rb') as f:
                header = f.read(18)
                if header[:4] != split.ZSTD_MAGIC or (split.frame_size(header) or OUTPUT_LIMIT + 1) > OUTPUT_LIMIT:
                    return None
                dictionary_id = split.zs_dict_id(header)
                dictionary = split.ZDICTS.get(dictionary_id)
                if dictionary_id and (not dictionary or len(dictionary) > 1 << 20):
                    return None
                if split.os.path.getsize(job[0]) > INPUT_LIMIT:
                    return None
                data = header + f.read(INPUT_LIMIT - len(header) + 1)
        except OSError:
            return None
        if len(data) > INPUT_LIMIT: return None
        return self.threads.submit(self.decode, data, dictionary)

    def buffer(self, raw, path, rel, head, found, trees):
        # These BNSH variations are self-contained. A Unity file can borrow type trees.
        cacheable = (self.cache and not split.GENERIC and head[:4] == split.ZSTD_MAGIC and raw.startswith((b'YB', b'FSHA', b'BNSH'))
                     and (raw[8:11] != bytes(3) or not __import__('unityfs').is_serialized(raw)))
        if cacheable:
            slot = hashlib.sha256(os.fsencode(rel))
            key = hashlib.sha256(self.tools + head[:4] + slot.digest() + hashlib.sha256(raw).digest()).digest()
            dest = self.cache / slot.hexdigest()
            previous = 0
            try:
                with dest.open('rb') as f:
                    previous = os.fstat(f.fileno()).st_size
                    if f.read(32) == key:
                        checksum, body = f.read(32), f.read()
                        if hashlib.sha256(body).digest() == checksum:
                            result = split.ResultUnpickler(io.BytesIO(body)).load()
                            self.hits += 1
                            return result
            except OSError:
                pass
        result = split.scan_buffer(raw, path, rel, head, found, trees)
        if not cacheable or not result[1] or result[3]: return result
        if not all('#BNSH@' in label and '#var' in label for label, _, _ in found.seen): return result
        room = min(64 << 20, CACHE_LIMIT - self.used + previous)
        if sum(len(v[2]) + len(v[3]) for v in result[1].values()) < room:
            body = pickle.dumps(result, pickle.HIGHEST_PROTOCOL)
            if len(body) + 64 <= room:
                try:
                    tmp = self.cache / 'scan.tmp'
                    with tmp.open('wb') as f:
                        f.write(key)
                        f.write(hashlib.sha256(body).digest())
                        f.write(body)
                        f.flush()
                        os.fsync(f.fileno())
                    os.replace(tmp, dest)
                    self.used += len(body) + 64 - previous
                except OSError as e:
                    print(f'split cache: {e}', flush=True)
                    self.cache = None
        return result

    def batch(self, jobs):
        results = []
        # A batch may contain many more files than workers. Bound outstanding input and output buffers.
        for i in range(0, len(jobs), self.width):
            group = jobs[i:i + self.width]
            pending = collections.deque(self.submit(j) for j in group)
            for job in group:
                item = pending.popleft()
                raw = item.result() if item else None
                if raw is not None: self.decoded += 1
                results.append(split.scan_file(job, raw))
                del item, raw
        return results


def main():
    workers, cache, tool = sys.argv[1:4]
    sys.argv = [tool, *sys.argv[4:]]
    width = max(1, min(4, int(workers)))
    os.environ['J'] = '1'
    with concurrent.futures.ThreadPoolExecutor(width) as pool:
        scan = PrepareScan(pool if width > 1 else None, width, Path(cache) if cache else None)
        split.PREPARE_SCAN = scan
        try:
            if tool == 'shader_split.py':
                import nso
                try: split.main()
                except nso.Error as e: split.red(str(e))
            else:
                runpy.run_path(str(HERE.parents[2] / 'scripts/split_android.py'), run_name='__main__')
        finally:
            split.PREPARE_SCAN = None
        print(f'split: {width} decode workers, {scan.decoded} frames, {scan.hits} scan results kept', flush=True)


if __name__ == '__main__':
    main()
