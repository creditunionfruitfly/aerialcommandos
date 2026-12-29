"""Flat glTF2 stage meshes with a handful of gray clay draws and no dependencies."""
from collections import defaultdict
import json
import struct
import numpy as np


def compact(points,triangles,labels,pitch):
    """Collapse vertices within a cell, then drop repeated, flat and reversed duplicates."""
    if pitch>0:
        cells=np.rint((points-points.min(axis=0))/pitch).astype(np.int64)
        width=cells.max(axis=0)+1
        order=(cells[:,0]*width[1]+cells[:,1])*width[2]+cells[:,2]
        _,indices,counts=np.unique(order,return_inverse=True,return_counts=True)
        indices=indices.reshape(-1)
        triangles=indices[triangles]
        points=np.column_stack([np.bincount(indices,w)/counts for w in points.T])
    good=(triangles[:,0]!=triangles[:,1])&(triangles[:,0]!=triangles[:,2])&(triangles[:,1]!=triangles[:,2])
    triangles=triangles[good]
    labels=labels[good]
    a,b,c=points[triangles].transpose(1,0,2)
    area=np.cross(b-a,c-a)
    mask=(area*area).sum(axis=1)>1.e-16
    triangles=triangles[mask]
    labels=labels[mask]
    if pitch>0 and len(triangles):
        order=np.sort(triangles,axis=1).astype(np.int64)
        h=(order[:,0]*len(points)+order[:,1])*len(points)+order[:,2]
        _,first=np.unique(h,return_index=True)
        first.sort()
        triangles=triangles[first]
        labels=labels[first]
    return points,triangles,labels


def corners(points,triangles):
    """Smooth bevels by area, preserving the original triangle winding."""
    a,b,c=points[triangles].transpose(1,0,2)
    normals=np.cross(b-a,c-a)
    ids=triangles.flatten()
    result=np.column_stack([np.bincount(ids,weights=np.repeat(n,3)) for n in normals.T])
    lengths=np.linalg.norm(result,axis=1)
    if np.any(lengths<1.e-10):
        missing=np.flatnonzero(lengths<1.e-10)
        # Opposing small facets can cancel exactly. Use an incident face.
        vertex_order=np.argsort(ids,kind="stable")
        source=vertex_order[np.searchsorted(ids,missing,sorter=vertex_order)]//3
        result[missing]=normals[source]
        lengths[missing]=np.linalg.norm(normals[source],axis=1)
    return result/lengths[:,None]


class Clay:
    """Write world matrices into positions so the raw model origin is predictable."""
    def __init__(self,name,palette,roughness):
        self.name=name
        self.palette=palette
        self.roughness=roughness
        self.draws=defaultdict(list)
        self.blob=bytearray()
        self.views=[]
        self.accessors=[]
        self.report=defaultdict(lambda:[0,0,0])

    def add(self,tag,positions,triangles,tints,pitch):
        if not len(triangles):
            return
        points,faces,marks=compact(positions,triangles,tints,pitch)
        item=self.report[tag]
        item[0]+=1
        item[1]+=len(triangles)
        item[2]+=len(faces)
        for tint in np.unique(marks):
            group=faces[marks==tint]
            used,indices=np.unique(group,return_inverse=True)
            self.draws[int(tint)].append((points[used],indices.reshape((-1,3))))

    def accessor(self,values,kind,component,vertex,limits=False):
        v={"buffer":0,"byteOffset":len(self.blob),"byteLength":values.nbytes,
           "target":34962 if vertex else 34963}
        entry={"type":kind,"count":len(values),"componentType":component,"bufferView":len(self.views)}
        if limits:
            entry["min"]=values.min(axis=0).tolist()
            entry["max"]=values.max(axis=0).tolist()
        self.views.append(v)
        self.accessors.append(entry)
        self.blob.extend(values.tobytes())
        self.blob.extend(b"\x00"*(-len(self.blob)%4))
        return len(self.accessors)-1

    def glb(self):
        groups=[]
        materials=[]
        for index,chunks in sorted(self.draws.items()):
            points=np.concatenate([chunk[0] for chunk in chunks])
            offsets=np.cumsum([0]+[len(p) for p,_ in chunks])
            triangles=np.concatenate([f+offsets[i] for i,(_,f) in enumerate(chunks)])
            normals=corners(points,triangles).astype("<f4")
            points=points.astype("<f4")
            if not (np.isfinite(normals).all() and np.isfinite(points).all()):
                raise ValueError(self.name+" carries an invalid vertex")
            attrs=dict(POSITION=self.accessor(points,"VEC3",5126,True,True),
                       NORMAL=self.accessor(normals,"VEC3",5126,True))
            short=len(points)<65535
            indices=self.accessor(triangles.flatten().astype("<u2" if short else "<u4"),
                                  "SCALAR",5123 if short else 5125,False)
            groups.append(dict(attributes=attrs,material=len(materials),indices=indices,mode=4))
            color=[self.palette[index]]*3+[1]
            surface=dict(baseColorFactor=color,metallicFactor=0,roughnessFactor=self.roughness)
            materials.append(dict(name="Clay "+str(index+1),pbrMetallicRoughness=surface,doubleSided=True))
        if not groups:
            raise ValueError("Empty stage mesh "+self.name)
        document=dict(asset=dict(version="2.0",generator="Capy Aerial Commandos / Blender clay"),
                      scene=0,scenes=[dict(nodes=[0])],nodes=[dict(name=self.name,mesh=0)],
                      meshes=[dict(name=self.name,primitives=groups)],materials=materials,
                      buffers=[dict(byteLength=len(self.blob))],bufferViews=self.views,accessors=self.accessors)
        data=json.dumps(document,separators=(",",":"),allow_nan=False).encode()
        data+=b" "*(-len(data)%4)
        header=struct.pack("<4sIII4s",b"glTF",2,28+len(data)+len(self.blob),len(data),b"JSON")
        return header+data+struct.pack("<I4s",len(self.blob),b"BIN\x00")+self.blob
