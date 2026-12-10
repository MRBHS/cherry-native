"""Canonical source bytes for pack identity. A 64-hex EQUIV suffix is the
SHA-256 of an audited replacement. Its file holds the original bytes whose
outputs it preserves. Editing the replacement automatically ends the mapping."""
import hashlib
from pathlib import Path


def canonical(path, equiv):
    path = Path(path)
    data = path.read_bytes()
    predecessor = equiv / (path.name + '.' + hashlib.sha256(data).hexdigest())
    return predecessor.read_bytes() if predecessor.is_file() else data
