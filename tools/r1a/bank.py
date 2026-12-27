"""R1-A private study bank. Standard ZIP/deflate, little-endian C-order arrays.
Read-only inspection needs Python + NumPy. No master assets or renderer dependencies.
"""
import hashlib
import json
import math
import re
import zipfile

import numpy as np

FORMAT = "r1a.study.1"
TYPES = {"<f2", "<f4", "|u1", "<u2", "<u4"}
LIMIT = 64 << 20


def require(test, detail):
    if not test:
        raise ValueError(str(detail))


def sha(data):
    return hashlib.sha256(data).hexdigest()


def encode(data):
    return json.dumps(data, sort_keys=True, ensure_ascii=False,
                      allow_nan=False, separators=(",", ":")).encode()


def unique(pairs):
    d = dict(pairs)
    require(len(d) == len(pairs), "duplicate JSON key")
    return d


class Writer:
    def __init__(self, directory):
        self.directory = directory
        self.files = {}
        self.arrays = {}
        self.sizes = {}
        self.source_bytes = 0

    def __enter__(self):
        return self

    def __exit__(self, *_):
        for stream in self.files.values():
            stream.close()

    def write(self, part, name, data):
        if part not in self.files:
            self.files[part] = zipfile.ZipFile(self.directory / (part+".r1a"), "x")
        info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
        info.create_system = 0
        info.external_attr = 32
        self.files[part].writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=4)

    def put(self, name, array, *, sparse=False, reference=False):
        require(name not in self.arrays, name)
        part = "reference" if reference else "yard"
        a = np.asarray(array)
        require(a.dtype.str in TYPES and 0 < a.nbytes <= LIMIT and np.isfinite(a).all(), name)
        desc = dict(part=part, shape=list(a.shape), dtype=a.dtype.str)
        self.source_bytes += a.nbytes
        if sparse:
            require(a.ndim == 2, name)
            y = np.flatnonzero(a.any(axis=1))
            if not len(y):
                desc["zero"] = True
                self.arrays[name] = desc
                return
            x = np.flatnonzero(a.any(axis=0))
            y0, y1, x0, x1 = map(int, (y[0], y[-1]+1, x[0], x[-1]+1))
            desc["box"] = [x0, y0, x1, y1]
            a = a[y0:y1, x0:x1]
        data = a.tobytes()
        token = desc["sha256"] = sha(data)
        if (part, token) not in self.sizes:
            self.write(part, token, data)
            self.sizes[part, token] = len(data)
        self.arrays[name] = desc

    def finish(self, meta):
        for part in ("yard", "reference"):
            arrays = {k: v for k, v in self.arrays.items() if v["part"] == part}
            manifest = dict(format=FORMAT, part=part, asset=meta["asset"], identity=meta["identity"],
                            arrays=arrays, metadata=meta if part == "yard" else {})
            if part == "yard":
                self.main_hash = sha(encode(manifest))
            else:
                manifest["yardIndex"] = self.main_hash
            self.write(part, "index.json", encode(manifest))


class Bank:
    """Use one verified bank without opening loose files or falling back to another edition."""
    def __init__(self, path, *, yard=None):
        part = "yard" if yard is None else "reference"
        self.file = zipfile.ZipFile(path)
        try:
            names = self.file.namelist()
            require(0 < len(names) <= 4096 and len(names) == len(set(names)), "member count")
            require(self.file.getinfo("index.json").file_size <= 8 << 20, "index size")
            data = self.file.read("index.json")
            self.hash = sha(data)
            idx = json.loads(data, object_pairs_hook=unique)
            require(idx["format"] == FORMAT and idx["part"] == part, "study format")
            self.meta = idx["metadata"]
            self.arrays = idx["arrays"]
            if yard is not None:
                require(idx["yardIndex"] == yard.hash and idx["identity"] == yard.meta["identity"]
                        and idx["asset"] == yard.meta["asset"], "mixed package")
            else:
                require(idx["identity"] == self.meta["identity"] and idx["asset"] == self.meta["asset"],
                        "asset ID")
            members = {"index.json"}
            for name, row in self.arrays.items():
                dtype = row["dtype"]
                shape = row["shape"]
                require(row["part"] == part and dtype in TYPES and 1 <= len(shape) <= 4 and
                        all(type(n) is int and 0 < n <= 10**6 for n in shape), name)
                size = np.dtype(dtype).itemsize
                require(math.prod(shape)*size <= LIMIT, name)
                if row.get("zero"):
                    require("box" not in row and "sha256" not in row and len(shape) == 2, name)
                    continue
                if "box" in row:
                    x0, y0, x1, y1 = row["box"]
                    require(len(shape) == 2 and all(type(x) is int for x in row["box"]) and
                            0 <= x0 < x1 <= shape[1] and 0 <= y0 < y1 <= shape[0], name)
                    shape = [y1-y0, x1-x0]
                token = row["sha256"]
                require(re.fullmatch("[0-9a-f]{64}", token)
                        and self.file.getinfo(token).file_size == math.prod(shape)*size, name)
                members.add(token)
            require(set(names) == members, "unknown members")
        except Exception:
            self.file.close()
            raise

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.file.close()

    def get(self, name):
        row = self.arrays[name]
        if row.get("zero"):
            return np.zeros(row["shape"], row["dtype"])
        data = self.file.read(row["sha256"])
        require(sha(data) == row["sha256"], name)
        a = np.frombuffer(data, row["dtype"])
        if "box" not in row:
            return a.reshape(row["shape"])
        x0, y0, x1, y1 = row["box"]
        result = np.zeros(row["shape"], row["dtype"])
        result[y0:y1, x0:x1] = a.reshape(y1-y0, x1-x0)
        return result
