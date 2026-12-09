#!/usr/bin/env python3
"""Baja la imagen oficial devkitpro/devkitppc de Docker Hub (sin Docker) y extrae opt/devkitpro.
Uso: python3 pull_dkp.py [imagen] [tag] [destino_raiz]"""
import hashlib, json, os, shutil, sys, tarfile, tempfile, urllib.request, urllib.error

IMG = sys.argv[1] if len(sys.argv) > 1 else "devkitpro/devkitppc"
TAG = sys.argv[2] if len(sys.argv) > 2 else "latest"
ROOT = sys.argv[3] if len(sys.argv) > 3 else "/"
REG = "https://registry-1.docker.io/v2/" + IMG
KEEP = "opt/devkitpro"

class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *a, **k): return None
opener = urllib.request.build_opener(NoRedirect)

def token():
    u = f"https://auth.docker.io/token?service=registry.docker.io&scope=repository:{IMG}:pull"
    return json.load(urllib.request.urlopen(u, timeout=60))["token"]
TOK = token()

def get(url, accept=None):
    h = {"Authorization": "Bearer " + TOK}
    if accept: h["Accept"] = accept
    try:
        return opener.open(urllib.request.Request(url, headers=h), timeout=120)
    except urllib.error.HTTPError as e:
        if e.code in (301, 302, 303, 307, 308):   # blobs van a un CDN firmado: sin Authorization
            return urllib.request.urlopen(e.headers["Location"], timeout=120)
        raise

ACC = ",".join(["application/vnd.oci.image.index.v1+json",
                "application/vnd.docker.distribution.manifest.list.v2+json",
                "application/vnd.oci.image.manifest.v1+json",
                "application/vnd.docker.distribution.manifest.v2+json"])
m = json.load(get(f"{REG}/manifests/{TAG}", ACC))
if "manifests" in m:
    d = next(x["digest"] for x in m["manifests"]
             if x.get("platform", {}).get("architecture") == "amd64" and x["platform"].get("os") == "linux")
    m = json.load(get(f"{REG}/manifests/{d}", ACC))
layers = m["layers"]
total = sum(l.get("size", 0) for l in layers)
print(f"{IMG}:{TAG}: {len(layers)} capas, {total/2**20:.0f} MB comprimidos", flush=True)

stage = os.path.join(ROOT, "opt", ".dkp-img")
shutil.rmtree(stage, ignore_errors=True); os.makedirs(stage)
for i, l in enumerate(layers, 1):
    dg = l["digest"]
    with tempfile.NamedTemporaryFile(dir=os.path.join(ROOT, "opt"), delete=False) as f:
        r = get(f"{REG}/blobs/{dg}"); h = hashlib.sha256(); n = 0
        while True:
            b = r.read(1 << 20)
            if not b: break
            f.write(b); h.update(b); n += len(b)
        tmp = f.name
    if "sha256:" + h.hexdigest() != dg:
        os.unlink(tmp); sys.exit(f"capa {i}: sha256 no coincide")
    print(f"  capa {i}/{len(layers)}: {n/2**20:.0f} MB ok", flush=True)
    with tarfile.open(tmp, "r:*") as t:
        for mem in t:
            name = mem.name.lstrip("./")
            if not (name == KEEP or name.startswith(KEEP + "/")): continue
            d, b = os.path.split(name)
            if b == ".wh..wh..opq":
                p = os.path.join(stage, d)
                if os.path.isdir(p):
                    for c in os.listdir(p):
                        q = os.path.join(p, c)
                        shutil.rmtree(q) if os.path.isdir(q) and not os.path.islink(q) else os.unlink(q)
                continue
            if b.startswith(".wh."):
                p = os.path.join(stage, d, b[4:])
                if os.path.isdir(p) and not os.path.islink(p): shutil.rmtree(p)
                elif os.path.lexists(p): os.unlink(p)
                continue
            p = os.path.join(stage, name)
            if os.path.lexists(p) and not (mem.isdir() and os.path.isdir(p)):
                shutil.rmtree(p) if os.path.isdir(p) and not os.path.islink(p) else os.unlink(p)
            t.extract(mem, stage, filter="tar")
    os.unlink(tmp)

dst = os.path.join(ROOT, KEEP)
if os.path.lexists(dst): shutil.rmtree(dst)
os.rename(os.path.join(stage, KEEP), dst)
shutil.rmtree(stage, ignore_errors=True)
print("devkitPro listo en", dst)
