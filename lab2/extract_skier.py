"""Extract this skier's model-space bind pose and palette for the box shader."""
import json
import struct
import sys
from pathlib import Path

data = Path(sys.argv[1]).read_bytes()
magic, version, size, n, kind = struct.unpack_from("<4sIII4s", data)
if (magic, version, size, kind) != (b"glTF", 2, len(data), b"JSON"):
    raise ValueError("Expected a GLB 2.0 file")
doc = json.loads(data[20:20+n])
binary = memoryview(data)[28+n:]


def view(i):
    v = doc["bufferViews"][i]
    start = v.get("byteOffset", 0)
    return binary[start:start+v["byteLength"]]


def read(i):
    a = doc["accessors"][i]
    fmt = "<" + {"VEC3":"3", "VEC2":"2", "SCALAR":"1"}[a["type"]] + {
        5126:"f", 5123:"H", 5125:"I", 5121:"B"}[a["componentType"]]
    buf = view(a["bufferView"])
    stride = doc["bufferViews"][a["bufferView"]].get("byteStride", struct.calcsize(fmt))
    return [struct.unpack_from(fmt, buf, a.get("byteOffset", 0)+j*stride)
            for j in range(a["count"])]


vertices = []
indices = []
for mesh in doc["meshes"]:
    for p in mesh["primitives"]:
        if p.get("mode", 4) != 4 or p["material"] != 0:
            raise ValueError("Expected triangles sharing the skier palette")
        attrs = p["attributes"]
        offset = len(vertices)
        for pos, normal, uv in zip(*(read(attrs[k]) for k in ("POSITION","NORMAL","TEXCOORD_0"))):
            # Bake subtle directional shading into the existing vertex colour.
            light = 0.72 + 0.28 * max(0, sum(a*b for a,b in zip(normal, (-0.36,0.8,0.48))))
            vertices.append((*pos, light, light, light, *uv))
        indices.extend(offset+i for i, in read(p["indices"]))

tex = doc["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"]["index"]
png = view(doc["images"][doc["textures"][tex]["source"]]["bufferView"])
with Path(sys.argv[2]).open("w") as out:
    out.write("namespace skierData {\nstatic const float vertices[] = {\n")
    for row in vertices:
        out.write(",".join(f"{x:.8e}f" for x in row)+",\n")
    out.write("};\nstatic const unsigned indices[] = {\n")
    for i in range(0,len(indices),24):
        out.write(",".join(map(str,indices[i:i+24]))+",\n")
    out.write("};\nstatic const unsigned char palette[] = {"+",".join(map(str,png))+"};\n}\n")
print("Skier:",len(vertices),"vertices,",len(indices)//3,"triangles")

