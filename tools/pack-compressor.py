"""Offline converter for Poly Haven's single-node compressor. Keeps original UV seams.
The tiny separate gauge glass is omitted; the underlying painted dial remains."""
import json
import pathlib
import struct
import sys

source = pathlib.Path(sys.argv[1])
doc = json.loads((source / 'old_military_compressor_1k.gltf').read_text())
assert doc['nodes'] == [{'mesh': 0, 'name': 'old_military_compressor'}]
blob = (source / doc['buffers'][0]['uri']).read_bytes()


def data(idx, fmt):
    a = doc['accessors'][idx]
    view = doc['bufferViews'][a['bufferView']]
    start = view.get('byteOffset', 0) + a.get('byteOffset', 0)
    stride = view.get('byteStride', struct.calcsize(fmt))
    return [struct.unpack_from('<' + fmt, blob, start + j * stride) for j in range(a['count'])]


prim = doc['meshes'][0]['primitives'][0]
xyz = data(prim['attributes']['POSITION'], '3f')
normals = data(prim['attributes']['NORMAL'], '3f')
uv = data(prim['attributes']['TEXCOORD_0'], '2f')
indices = data(prim['indices'], {5123: 'H', 5125: 'I'}[doc['accessors'][prim['indices']]['componentType']])
limits = [(min(c), max(c)) for c in zip(*xyz)]
span = [b-a for a,b in limits]
with open(sys.argv[2], 'wb') as out:
    out.write(struct.pack('<4sII', b'DCM1', len(xyz), len(indices)))
    for pos, n, tex in zip(xyz, normals, uv):
        # Inverse nonuniform normalization on the normal keeps it correct once the
        # instance restores the source aspect ratio via its normal matrix.
        p = [(v-a)/s-.5 for v,(a,b),s in zip(pos,limits,span)]
        nn = [v*s for v,s in zip(n,span)]
        length = sum(v*v for v in nn)**.5 or 1
        out.write(struct.pack('<8f', p[0],p[1],-p[2], nn[0]/length,nn[1]/length,-nn[2]/length,*tex))
    for i in range(0,len(indices),3):
        out.write(struct.pack('<3I',indices[i][0],indices[i+2][0],indices[i+1][0]))
print(len(indices)//3, 'triangles, source size (m):', *span)
