"""Intern identical glTF buffer views in Blender's binary exports, losslessly."""
import json
import struct


def pack(path):
    source=path.read_bytes()
    magic,version,size,n,label=struct.unpack_from("<4sIII4s",source)
    if (magic,version,size,label)!=(b"glTF",2,len(source),b"JSON"):
        raise ValueError("Expected binary glTF2 from Blender")
    scene=json.loads(source[20:20+n])
    length,label=struct.unpack_from("<I4s",source,20+n)
    old=source[28+n:]
    if length!=len(old) or label!=b"BIN\x00" or len(scene["buffers"])!=1:
        raise ValueError("The runtime model needs a single packed buffer")
    lookups=[]
    views=[]
    output=bytearray()
    seen={}
    for original in scene["bufferViews"]:
        view=original.copy()
        offset=view.pop("byteOffset",0)
        payload=old[offset:offset+view["byteLength"]]
        if view["buffer"]!=0 or len(payload)!=view["byteLength"] or "extensions" in view:
            raise ValueError("Unsupported or truncated buffer view")
        key=(tuple(sorted(view.items())),payload)
        if key not in seen:
            seen[key]=len(views)
            views.append(dict(view,byteOffset=len(output)))
            output.extend(payload)
            output.extend(b"\0"*(-len(output)%4))
        lookups.append(seen[key])

    # Sparse target indices, values and image bytes all use this same reference.
    # Validate every remapped span against its exact source bytes before writing.
    def rewrite(value):
        if isinstance(value,list):
            for item in value:
                rewrite(item)
        elif isinstance(value,dict):
            for name,item in value.items():
                if name=="bufferView":
                    value[name]=lookups[item]
                    previous=scene["bufferViews"][item]
                    current=views[value[name]]
                    a=previous.get("byteOffset",0)
                    b=current["byteOffset"]
                    size=current["byteLength"]
                    if old[a:a+size]!=output[b:b+size]:
                        raise ValueError("Changed payload while sharing sparse shape data")
                else:
                    rewrite(item)
    rewrite(scene)
    scene["bufferViews"]=views
    scene["buffers"][0]["byteLength"]=len(output)
    data=json.dumps(scene,separators=(",",":"),allow_nan=False).encode()
    data+=b" "*(-len(data)%4)
    result=struct.pack("<4sIII4s",magic,version,28+len(data)+len(output),len(data),b"JSON")
    result+=data+struct.pack("<I4s",len(output),b"BIN\x00")+output
    path.write_bytes(result)
    print("Shared",len(lookups)-len(views),"identical views and removed",
          len(source)-len(result),"bytes",flush=True)
