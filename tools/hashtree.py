"""Compare SHA-256 of every file in two or more directory trees. Usage: python -I hashtree.py <out.tsv> <dir1> <dir2> ..."""
import hashlib, os, sys

out_path, roots = sys.argv[1], sys.argv[2:]


def tree(root):
    res = {}
    for dp, _, fns in os.walk(root):
        for fn in fns:
            p = os.path.join(dp, fn)
            h = hashlib.sha256()
            with open(p, "rb") as f:
                for chunk in iter(lambda: f.read(1 << 22), b""):
                    h.update(chunk)
            res[os.path.relpath(p, root)] = (os.path.getsize(p), h.hexdigest())
    return res


trees = [tree(r) for r in roots]
base = trees[0]
mismatch = 0
with open(out_path, "w", encoding="utf-8") as f:
    f.write("size\tsha256\trelpath\n")
    for rel in sorted(base):
        f.write(f"{base[rel][0]}\t{base[rel][1]}\t{rel}\n")
for r, t in zip(roots[1:], trees[1:]):
    diff = [k for k in set(base) | set(t) if base.get(k) != t.get(k)]
    mismatch += len(diff)
    print(f"{r}: {len(t)} files, {len(diff)} differ from {roots[0]}", diff[:10])
print(f"{roots[0]}: {len(base)} files; manifest -> {out_path}; total mismatches {mismatch}")
sys.exit(1 if mismatch else 0)
