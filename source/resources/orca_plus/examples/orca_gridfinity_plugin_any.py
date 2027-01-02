# /// script
# requires-python = ">=3.12"
#
# [tool.orcaslicer.plugin]
# name = "Gridfinity Generator"
# description = "Orca PLUS example. Generates open bins and baseplates on a 42 mm grid."
# author = "Orca PLUS"
# version = "1.1.0"
# ///
"""Standalone Orca PLUS tool. Install with Plugins and enable the Script capability."""
import math
import json
import orca

DEFAULTS = {
    "baseplate": False, "dividers": False, "columns": 2, "rows": 1, "units": 4, "wall": 1.2, "floor": 2.0,
    "orca_plus": {
        "version": 1,
        "tool": {
            "label": "Gridfinity", "icon": "▦",
            "categories": [
                {"title": "Grid", "fields": [
                    {"key": "baseplate", "label": "Baseplate instead of bin"},
                    {"key": "columns", "label": "Width (42 mm units)", "min": 1, "max": 8},
                    {"key": "rows", "label": "Depth (42 mm units)", "min": 1, "max": 8},
                    {"key": "units", "label": "Bin height (7 mm units)", "min": 2, "max": 30}]},
                {"title": "Bin shell", "fields": [
                    {"key": "dividers", "label": "One compartment per cell"},
                    {"key": "wall", "label": "Wall (mm)", "min": 0.6, "max": 3.0, "step": 0.1},
                    {"key": "floor", "label": "Floor (mm)", "min": 1.0, "max": 5.0, "step": 0.1}]}
            ]
        }
    }
}



def group(title, *fields):
    controls = []
    for key, label, value, *limits in fields:
        DEFAULTS[key] = value
        controls.append(dict(key=key, label=label, **dict(zip(("min", "max", "step"), limits))))
    DEFAULTS["orca_plus"]["tool"]["categories"].append(dict(title=title, fields=controls))


group("Bin details",
      ("include_lip", "Stacking lip", False),
      ("divx", "Compartments X", 1, 0, 10),
      ("divy", "Compartments Y", 1, 0, 10),
      ("depth", "Depth (0 = full)", 0., 0, 210),
      ("scoop", "Scoop (0 to 1)", 0., 0, 1),
      ("cut_cylinders", "Round pockets", False),
      ("cd", "Pocket diameter", 10., 1, 320),
      ("c_chamfer", "Pocket chamfer", .5, 0, 5))
group("Mounting",
      ("magnet_holes", "6 x 2 mm magnets", False),
      ("screw_holes", "M3 holes (bin)", False),
      ("only_corners", "Outer corners only", False),
      ("chamfer_holes", "Hole chamfer", True),
      ("crush_ribs", "Magnet grip ribs", False))
group("Optional - OpenSCAD + Gridfinity Rebuilt",
      ("rebuilt", "Use Rebuilt engine", False),
      ("directory", "Rebuilt folder", ""),
      ("openscad", "OpenSCAD CLI", r"C:\Program Files\OpenSCAD\openscad.com"),
      ("half_grid", "Half grid", False),
      ("gridz_define", "Height mode (0-3)", 0, 0, 3),
      ("gridz", "Height override", 0., 0, 500),
      ("height_internal", "Solid height (mm)", 0., 0, 500),
      ("enable_zsnap", "Snap height to 7 mm", False),
      ("style_tab", "Label type (0-5)", 5, 0, 5),
      ("place_tab", "Top left label only", False),
      ("refined_holes", "Refined holes", False),
      ("printable_hole_top", "Bridge hole roofs", True),
      ("enable_thumbscrew", "Thumbscrew", False))
group("Rebuilt - Baseplate",
      ("style_plate", "Plate style (0-4)", 0, 0, 4),
      ("style_hole", "Fastener style (0-2)", 0, 0, 2),
      ("d_screw", "Screw diameter", 3.35, 1, 10, .05),
      ("d_screw_head", "Head diameter", 5., 1, 15),
      ("screw_spacing", "Screw spacing", .5, 0, 1),
      ("n_screws", "Screw count", 1, 1, 3),
      ("distancex", "Overall width", 0., 0, 1000),
      ("distancey", "Overall depth", 0., 0, 1000),
      ("fitx", "Alignment X", 0., -1, 1),
      ("fity", "Alignment Y", 0., -1, 1))
group("Rebuilt - Resolution",
      ("fa", "Angle (degrees)", 4., 1, 30),
      ("fs", "Edge length (mm)", .25, .05, 5, .05))


def rebuilt_args(c):
    plate = c["baseplate"]
    keys = ("style_plate style_hole d_screw d_screw_head screw_spacing n_screws distancex distancey fitx fity"
            if plate else "half_grid gridz_define height_internal enable_zsnap include_lip divx divy depth "
            "cut_cylinders cd c_chamfer style_tab scoop only_corners refined_holes magnet_holes screw_holes "
            "printable_hole_top enable_thumbscrew")
    params = {k: c[k] for k in (keys+" chamfer_holes crush_ribs").split()}
    params.update(gridx=c["columns"], gridy=c["rows"])
    params.update({"$fa": c["fa"], "$fs": c["fs"]})
    if plate:
        params.update(enable_magnet=c["magnet_holes"])
    else:
        if c["refined_holes"] and c["magnet_holes"]:
            raise ValueError("Choose either refined holes or magnet holes.")
        params.update(gridz=c["gridz"] or c["units"], place_tab=int(c["place_tab"]))
        if c["dividers"]:
            params.update(divx=c["columns"], divy=c["rows"])
    args = []
    for key, value in params.items():
        if type(value) not in (int, float, bool) or not math.isfinite(value):
            raise ValueError("Invalid Rebuilt parameter: " + key)
        args.extend(["-D", key+"="+json.dumps(value)])
    return args


def run_rebuilt(c):
    import subprocess
    import tempfile
    from pathlib import Path
    exe = Path(c["openscad"])
    kind = "baseplate" if c["baseplate"] else "bins"
    script = Path(c["directory"]) / ("gridfinity-rebuilt-"+kind+".scad")
    if not exe.is_absolute() or exe.name.lower() not in ("openscad.com","openscad.exe","openscad"):
        raise ValueError("Select the full path to the OpenSCAD CLI.")
    if not script.is_absolute() or not script.is_file() or not exe.is_file():
        raise ValueError("Check the Rebuilt source folder and OpenSCAD executable paths.")
    with tempfile.TemporaryDirectory(prefix="gridfinity-") as tmp:
        target = Path(tmp)/("Gridfinity-"+kind+".stl")
        cmd = [str(exe), "-o", str(target), *rebuilt_args(c), str(script)]
        result = subprocess.run(cmd, capture_output=True, timeout=180, creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0))
        if result.returncode or not target.exists() or target.stat().st_size < 84:
            raise ValueError("OpenSCAD failed. " + result.stderr.decode(errors="replace")[-500:])
        orca.host.tools.call("project_import", {"paths": [str(target)]})


def generate(nx, ny, units, wall, floor, baseplate=False, dividers=False, **options):
    """Generate an indexed manifold without relying on third-party modules."""
    opt = dict(DEFAULTS, **options)
    mounted = opt["magnet_holes"] or (not baseplate and opt["screw_holes"])
    if not (1 <= nx <= 8 and 1 <= ny <= 8 and 2 <= units <= 30
            and 0.6 <= wall <= 3 and 1 <= floor <= 5):
        raise ValueError("Invalid bin dimensions")
    vertices, faces, ids = [], [], {}
    signs = [(1, 1), (-1, 1), (-1, -1), (1, -1)]
    segments = 8

    def vertex(x, y, z):
        xyz = (round(x, 6), round(y, 6), round(z, 6))
        if xyz not in ids:
            ids[xyz] = len(vertices)
            vertices.append(xyz)
        return ids[xyz]

    def tri(a, b, c):
        if a != b and b != c and c != a:
            faces.append((a, b, c))

    def band(low, high):
        for i in range(len(low)):
            tri(low[i-1], low[i], high[i])
            tri(low[i-1], high[i], high[i-1])

    def cap(ring, center, reverse):
        for i in range(len(ring)):
            a, b = ring[i-1], ring[i]
            tri(center, b, a) if reverse else tri(center, a, b)

    def mounting_cap(ring, cx, cy, upward):
        # Quarter the footprint. Side midpoints also split the adjoining wall.
        z = vertices[ring[0]][2]
        center = vertex(cx, cy, z)
        step = segments + 1
        mids = []
        for i in range(0, len(ring), step):
            a, b = vertices[ring[i-1]], vertices[ring[i]]
            mids.append(vertex((a[0]+b[0])/2, (a[1]+b[1])/2, z))
        for k, (sx, sy) in enumerate(signs):
            border = [center, mids[k], *ring[k*step:(k+1)*step], mids[(k+1)%4]]
            if opt["only_corners"] and (ix != (nx-1 if sx>0 else 0) or iy != (ny-1 if sy>0 else 0)):
                for j in range(2,len(border)):
                    tri(center,border[j-1],border[j]) if upward else tri(center,border[j],border[j-1])
                continue
            x, y = cx+13*sx, cy+13*sy
            # Interpolate rays around each bore, keeping the outer edges intact.
            angles = [math.atan2(vertices[i][1]-y,vertices[i][0]-x) for i in border]
            rays, ends = [], []
            for j, a in enumerate(angles):
                arc = (angles[(j+1)%len(border)]-a)%(2*math.pi)
                n = math.ceil(arc/(math.pi/10))
                rays.extend(a+arc*m/n for m in range(n))
                ends.append(len(rays))
            magnet = opt["magnet_holes"]
            r = 3.15 if magnet else 1.65
            profile = [(0,r)]
            if opt["chamfer_holes"]:
                profile = [(0,r+.25),(.25,r)]
            if magnet:
                profile.append((2.2,r))
                if not upward and opt["screw_holes"]:
                    profile.append((2.2,1.65))
            if not upward and opt["screw_holes"]:
                profile.append((5,1.65))
            prev = None
            for depth, radius in profile:
                h = z-depth if upward else z+depth
                hole = []
                for a in rays:
                    rr = radius
                    if opt["crush_ribs"] and radius==3.15:
                        rr -= .2*max(0.,1-abs(math.sin(2*a))/.32)
                    hole.append(vertex(x+rr*math.cos(a),y+rr*math.sin(a),h))
                if prev is None:
                    start = 0
                    for j, end in enumerate(ends):
                        a,b = border[j],border[(j+1)%len(border)]
                        # Split the fan at the ray normal to this edge. A
                        # single fan across a wide arc can cut through a bore.
                        mid=min(range(start,end+1),key=lambda q:math.dist(vertices[hole[q%len(hole)]],vertices[a])+math.dist(vertices[hole[q%len(hole)]],vertices[b]))
                        c=hole[mid%len(hole)]
                        tri(a,b,c) if upward else tri(a,c,b)
                        for m in range(start,end):
                            d,e = hole[m],hole[(m+1)%len(hole)]
                            anchor=a if m<mid else b
                            tri(anchor,e,d) if upward else tri(anchor,d,e)
                        start=end
                else:
                    band(prev,hole) if upward else band(hole,prev)
                prev=hole
            cap(prev,vertex(x,y,h),not upward)

    def split_band(low, high, split_top=False):
        for i in range(len(low)):
            a,b,c,d = low[i-1],low[i],high[i],high[i-1]
            if i%(segments+1):
                tri(a,b,c)
                tri(a,c,d)
                continue
            v,w = (vertices[c],vertices[d]) if split_top else (vertices[a],vertices[b])
            mid = vertex(*[(x+y)/2 for x,y in zip(v,w)])
            if split_top:
                tri(a,b,c)
                tri(a,c,mid)
                tri(a,mid,d)
            else:
                tri(a,mid,c)
                tri(mid,b,c)
                tri(a,c,d)

    # Tile the underside. Adjacent feet share their seam vertices at z=5.
    outer = {}
    for ix in range(nx):
        for iy in range(ny):
            cx, cy = ix*42, iy*42
            if baseplate:
                # The cells share the horizontal grid edges. Only the outside
                # perimeter has vertical walls, so no coincident interior faces.
                levels = []
                for z, r in [(-3 if mounted else 0, None), (0, 1.05), (.8, 1.85), (2.6, 1.85), (4.3, 3.55), (4.3, None)]:
                    ring = []
                    for k, (sx, sy) in enumerate(signs):
                        for j in range(segments+1):
                            angle = (k + j/segments)*math.pi/2
                            x = sx*17 + math.cos(angle)*(r or 3.55)
                            y = sy*17 + math.sin(angle)*(r or 3.55)
                            scale = 1 if r else 21/max(abs(x), abs(y))
                            ring.append(vertex(cx + x*scale, cy + y*scale, z))
                    if mounted and len(levels)==1:
                        cap(levels[0],vertex(cx,cy,-3),True)
                        mounting_cap(ring,cx,cy,True)
                    elif mounted and len(levels)==2:
                        split_band(ring,levels[-1],True)
                    elif levels:
                        band(ring, levels[-1])
                    levels.append(ring)
                low, high = levels[0], levels[-1]
                for i in range(len(low)):
                    a, b = vertices[low[i-1]], vertices[low[i]]
                    if ((a[0] == b[0] and a[0] in (-21, nx*42-21)) or
                            (a[1] == b[1] and a[1] in (-21, ny*42-21))):
                        tri(low[i-1], low[i], high[i])
                        tri(low[i-1], high[i], high[i-1])
                continue
            low = None
            for z, r in [(0, .8), (.8, 1.6), (2.6, 1.6), (4.75, 3.75), (5, 4)]:
                ring = []
                for k, (sx, sy) in enumerate(signs):
                    edge_x = ix == (nx-1 if sx > 0 else 0)
                    edge_y = iy == (ny-1 if sy > 0 else 0)
                    for j in range(segments+1):
                        angle = (k + j/segments)*math.pi/2
                        dx, dy = math.cos(angle), math.sin(angle)
                        x = cx + sx*17 + dx*r
                        y = cy + sy*17 + dy*r
                        if z == 5:
                            if edge_x and edge_y:
                                x, y = cx+sx*17+dx*3.75, cy+sy*17+dy*3.75
                            else:
                                x = cx+sx*(20.75 if edge_x else 21)
                                y = cy+sy*(20.75 if edge_y else 21)
                                dx, dy = (sx if edge_x else 0), (sy if edge_y else 0)
                        idx = vertex(x, y, z)
                        ring.append(idx)
                        if z == 5 and (edge_x or edge_y):
                            outer[idx] = (dx, dy)
                if low is None:
                    if mounted:
                        mounting_cap(ring,cx,cy,False)
                    else:
                        cap(ring, vertex(cx, cy, 0), True)
                elif mounted and z==.8:
                    split_band(low,ring)
                else:
                    band(low, ring)
                low = ring
    if baseplate:
        return {"name": f"Gridfinity baseplate {nx}x{ny}", "vertices": vertices, "faces": faces}
    mx, my = (nx-1)*21, (ny-1)*21
    bottom = sorted(outer, key=lambda i: math.atan2(vertices[i][1]-my, vertices[i][0]-mx))

    def rim(z, inset):
        return [vertex(vertices[i][0]-inset*outer[i][0], vertices[i][1]-inset*outer[i][1], z)
                for i in bottom]

    h = units*7.
    band(bottom, rim(h,0))
    dx,dy = (nx,ny) if dividers else (opt["divx"],opt["divy"])
    if not dx or not dy:
        cap(rim(h,0),vertex(mx,my,h),False)
        return {"name":f"Gridfinity solid {nx}x{ny}", "vertices":vertices, "faces":faces}
    if not (1<=dx<=10 and 1<=dy<=10):
        raise ValueError("Invalid compartment count")
    inset = wall
    if opt["include_lip"]:
        inset = max(2.6,wall)
        loop = rim(h,0)
        for level,d in [(h+4.4,0),(h+4.4,.65),(h+2.8,inset-.55),(h+.7,inset-.55),(h,inset)]:
            nxt = rim(level,d)
            band(loop,nxt)
            loop=nxt
    else:
        band(rim(h,0),rim(h,inset))
    # Tile the opening independently of the feet. Connect the corner arcs
    # directly and stitch the unequal straight-edge divisions at each side.
    z0 = h-1.
    zfloor = h-opt["depth"] if opt["depth"] else 5+floor
    if zfloor < 5+floor-1e-6 or zfloor>=z0-.1:
        raise ValueError("Reduce pocket depth or increase bin height.")
    width, length = nx*42-.5-2*inset, ny*42-.5-2*inset
    sx0, sy0 = width/dx,length/dy
    if min(sx0,sy0)<=wall+4:
        raise ValueError("Too many compartments for the selected size.")
    outer_top = rim(h,inset)
    side = [[],[],[],[]]
    for i in outer_top:
        x,y,_ = vertices[i]
        for k,d in enumerate([x-mx,y-my,mx-x,my-y]):
            if abs(d-(length if k%2 else width)/2)<1e-5:
                side[k].append(i)
    lower = [set() for _ in range(4)]
    for ix in range(dx):
        for iy in range(dy):
            cx,cy=mx-width/2+(ix+.5)*sx0,my-length/2+(iy+.5)*sy0
            bounds=[]
            arc=3.75-inset
            for k,(sx,sy) in enumerate(signs):
                ex=ix==(dx-1 if sx>0 else 0)
                ey=iy==(dy-1 if sy>0 else 0)
                for j in range(segments+1):
                    a=(k+j/segments)*math.pi/2
                    x,y=cx+sx*sx0/2,cy+sy*sy0/2
                    if ex and ey:
                        x+=arc*(math.cos(a)-sx)
                        y+=arc*(math.sin(a)-sy)
                    idx=vertex(x,y,z0)
                    bounds.append(idx)
                    if ex and (not ey or j==(segments if k%2 else 0)):
                        lower[0 if sx>0 else 2].add(idx)
                    if ey and (not ex or j==(0 if k%2 else segments)):
                        lower[1 if sy>0 else 3].add(idx)
                    if ex and ey and j:
                        a0,b0=bounds[-2:]
                        u,v=[min(outer_top,key=lambda q:math.dist(vertices[q][:2],vertices[p][:2])) for p in (a0,b0)]
                        tri(u,v,b0)
                        tri(u,b0,a0)
            def cavity(z,front=0,bevel=0):
                result=[]
                for k,(sx,sy) in enumerate(signs):
                    for j in range(segments+1):
                        a=(k+j/segments)*math.pi/2
                        if opt["cut_cylinders"]:
                            r=opt["cd"]/2+bevel
                            if 2*r>min(sx0,sy0)-wall:
                                raise ValueError("Pocket and chamfer exceed available space.")
                            a-=(j/segments-.5)*math.pi/2*.5
                            x,y=cx+r*math.cos(a),cy+r*math.sin(a)
                        else:
                            rx=sx0/2-(.12 if ix==(dx-1 if sx>0 else 0) else wall/2)
                            ry=sy0/2-(.12 if iy==(dy-1 if sy>0 else 0) else wall/2)
                            radius=min(3.,rx*.7,(ry-front*.5)*.7)
                            if ix==(dx-1 if sx>0 else 0) and iy==(dy-1 if sy>0 else 0):
                                radius=arc-.12
                            x=cx+sx*(rx-radius)+radius*math.cos(a)
                            y=cy+sy*(ry-radius)+radius*math.sin(a)+(front if sy<0 else 0)
                        result.append(vertex(x,y,z))
                return result
            bevel=opt["c_chamfer"] if opt["cut_cylinders"] else 0
            if bevel>=z0-zfloor:
                raise ValueError("Reduce chamfer depth.")
            loop=cavity(z0,bevel=bevel)
            band(bounds,loop)
            if bevel:
                nxt=cavity(z0-bevel)
                band(loop,nxt)
                loop=nxt
            scoop=0 if opt["cut_cylinders"] else opt["scoop"]*min(sy0*.35,z0-zfloor-.05,18)
            for j in range(9 if scoop else 1):
                a=j*math.pi/16
                front=scoop*(1-math.cos(a))
                nxt=cavity(zfloor+scoop*(1-math.sin(a)),front)
                band(loop,nxt)
                loop=nxt
            cap(loop,vertex(cx,cy+front/2,zfloor),False)
    for k in range(4):
        def along(i):
            x,y,_=vertices[i]
            return (y,-x,-y,x)[k]
        top,bot=sorted(side[k],key=along),sorted(lower[k],key=along)
        i=j=0
        while i+1<len(top) or j+1<len(bot):
            if j+1==len(bot) or (i+1<len(top) and along(top[i+1])<=along(bot[j+1])):
                tri(top[i],top[i+1],bot[j])
                i+=1
            else:
                tri(top[i],bot[j+1],bot[j])
                j+=1
    return {"name":f"Gridfinity {nx}x{ny}x{units}", "vertices":vertices, "faces":faces}


class Gridfinity(orca.script.ScriptPluginCapabilityBase):
    def get_name(self):
        return "Gridfinity Generator"

    def get_default_config(self):
        return DEFAULTS

    def execute(self):
        config = dict(DEFAULTS)
        config.update(json.loads(self.get_config()) or {})
        if config["rebuilt"]:
            run_rebuilt(config)
        else:
            options = {k:config[k] for k in ("divx","divy","include_lip","depth","scoop","cut_cylinders",
                                             "cd","c_chamfer","magnet_holes","screw_holes","only_corners",
                                             "chamfer_holes","crush_ribs")}
            mesh = generate(int(config["columns"]), int(config["rows"]), int(config["units"]),
                            float(config["wall"]), float(config["floor"]), bool(config["baseplate"]),
                            bool(config["dividers"]), **options)
            if len(mesh["vertices"])>50000 or len(mesh["faces"])>100000:
                raise ValueError("Too many faces. Reduce grid size or use only corner holes.")
            orca.host.tools.call("object_add_mesh", mesh)
        return orca.ExecutionResult.success("Gridfinity model generated.")


@orca.plugin
class GridfinityPackage(orca.base):
    def register_capabilities(self):
        orca.request_permissions(tools=True)
        orca.register_capability(Gridfinity)
