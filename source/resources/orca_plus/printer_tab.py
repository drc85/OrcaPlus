"""Launch a separate PLUS editor without sharing writable Orca settings."""
from pathlib import Path
import socket, hashlib, json, os, shutil, subprocess, sys, tempfile

def copy_enabled_plugins(source, target, account, copies):
    # Keep cloud packages under their account scope. Orca still checks login and permissions.
    base = source / "orca_plugins"
    if not base.is_dir() or base.resolve().parent != source.resolve():
        return
    roots = [base]
    if account and all(c.isalnum() or c in "-_" for c in account):
        roots.append(base / "_subscribed" / account)
    for root in roots:
        if not root.is_dir() or not root.resolve().is_relative_to(base.resolve()):
            continue
        for package in root.iterdir():
            if package.name.startswith((".", "__")) or package.name in ("plugin_data", "_subscribed"):
                continue
            state = package / ".install_state.json"
            if not state.is_file() or state.is_symlink() or package.resolve().parent != root.resolve():
                continue
            try:
                meta = json.loads(state.read_text(encoding="utf-8-sig"))
            except (OSError, ValueError):
                continue
            if not isinstance(meta,dict) or meta.get("enabled") is not True:
                continue
            package_root = package.resolve()
            for parent, dirs, files in os.walk(package):
                # Prune virtual environments before enumeration, including their caches.
                dirs[:] = [d for d in dirs if d not in ("__whl_extracted__", "__pycache__", ".venv")
                           and (Path(parent)/d).resolve().is_relative_to(package_root)]
                dst = target / Path(parent).relative_to(source)
                dst.mkdir(parents=True,exist_ok=True)
                for name in files:
                    item = Path(parent)/name
                    if item.is_file() and item.resolve().is_relative_to(package_root):
                        copies.append((item,dst/name))
    config = base / "config.json"
    if config.is_file() and not config.is_symlink():
        (target / "orca_plugins").mkdir(exist_ok=True)
        shutil.copy2(config,target / "orca_plugins" / config.name)


# Sessions are private writable profiles. Only retire directories created by this
# helper, never the main profile, arbitrary old projects or a linked directory.
SESSION = ".orca-plus-session.json"

def _link(path):
    return path.is_symlink() or bool(getattr(path.lstat(),"st_file_attributes",0)&1024)

def _owned(path):
    import re
    return (path.is_absolute() and path.parent.name == "PrinterTabs"
            and bool(re.fullmatch(r"project-[a-z0-9_]{8}",path.name))
            and path.resolve(strict=True)==path and not _link(path)
            and (path/SESSION).is_file() and not (path/SESSION).is_symlink())

def _record(path, source, pid=0):
    data={"version":1,"path":str(path),"source":str(source),"pid":pid}
    temp=path/(SESSION+".new")
    with temp.open("x", encoding="utf-8") as stream:
        json.dump(data,stream)
    temp.replace(path/SESSION)

def _metadata(path):
    if not _owned(path):
        return None
    data=json.loads((path/SESSION).read_text(encoding="utf-8"))
    if (not isinstance(data,dict) or data.get("version")!=1 or data.get("path")!=str(path)
        or not isinstance(data.get("pid"),int) or not isinstance(data.get("source"),str)):
        return None
    return data

def _retire(path):
    import filecmp
    data=_metadata(path)
    if not data:
        return
    source=Path(data["source"])
    if not source.is_absolute() or path==source or source.is_relative_to(path):
        return
    generated={"system","plugins","log","python","plus-icons","orca_plugins"}
    known=generated|{"certs","env_maps","mcp","ota","user","printers","textures",
                     "OrcaSlicer.conf","OrcaSlicer.conf.bak","OrcaSlicer.conf.lock",
                     "user.lock","BambuNetworkEngine.conf","obn.conf","obn.env",
                     ".orcaslicer_machine_id",SESSION}
    keep=set()
    for entry in path.iterdir():
        if entry.name not in known and not entry.name.startswith("user_backup-"):
            keep.add(entry.name)
    def fail(err):
        raise err
    for parent,dirs,names in os.walk(path,onerror=fail):
        for name in dirs+names:
            item=Path(parent)/name
            if _link(item):
                return
            rel=item.relative_to(path)
            section=rel.parts[0]
            if "plugin_data" in rel.parts or item.suffix.lower() in (
                    ".3mf",".stl",".step",".stp",".obj",".amf",".blend",".dxf",".zip",".dmp"):
                keep.add(section)
            if item.is_file() and (section in ("printers","user") or section.startswith("user_backup-")):
                original=source/("printers" if section=="printers" else "user")/Path(*rel.parts[1:])
                if not original.is_file() or not filecmp.cmp(item,original,shallow=False):
                    keep.add(section)
    if keep:
        # Keep personal changes and crash recovery data. Reclaim only generated caches.
        for name in generated-keep:
            child=path/name
            if child.is_dir() and child.resolve(strict=True)==child and child.parent==path:
                shutil.rmtree(child)
        (path/SESSION).rename(path/".orca-plus-preserved.json")
    elif _owned(path):
        # Remove the marker last so an interrupted cleanup can be retried.
        for entry in path.iterdir():
            if entry.name==SESSION:
                continue
            if entry.resolve(strict=True)!=entry or entry.parent!=path:
                return
            if entry.is_dir():
                shutil.rmtree(entry)
            else:
                entry.unlink()
        (path/SESSION).unlink()
        path.rmdir()

def _exited(pid,wait):
    if os.name!="nt" or not 0<pid<2**32:
        return False
    import ctypes
    from ctypes import wintypes
    api=ctypes.WinDLL("kernel32",use_last_error=True)
    api.OpenProcess.argtypes=(wintypes.DWORD,wintypes.BOOL,wintypes.DWORD)
    api.OpenProcess.restype=wintypes.HANDLE
    api.WaitForSingleObject.argtypes=(wintypes.HANDLE,wintypes.DWORD)
    api.WaitForSingleObject.restype=wintypes.DWORD
    api.CloseHandle.argtypes=(wintypes.HANDLE,)
    handle=api.OpenProcess(0x00100000,False,pid)
    if not handle:
        return ctypes.get_last_error()==87
    try:
        return api.WaitForSingleObject(handle,0xffffffff if wait else 0)==0
    finally:
        api.CloseHandle(handle)

def watch(path,pid):
    import time
    data=_metadata(path)
    if not data or data["pid"]!=0 or pid<=0:
        return
    _record(path,data["source"],pid)
    reap(path.parent)
    if _exited(pid,True):
        try:
            data,_=json.JSONDecoder().raw_decode((path/"OrcaSlicer.conf").read_text(encoding="utf-8-sig"))
            remember_materials(data,path.parent)
        except (ValueError,OSError,KeyError,TypeError):pass
        for delay in (0.25,1,3):
            time.sleep(delay)
            try:
                _retire(path)
                break
            except OSError:
                continue

def reap(root):
    # A previous watcher may have gone away during Windows shutdown.
    import time
    if root.name!="PrinterTabs":
        return
    for path in root.glob("project-*"):
        try:
            if not (path/SESSION).is_file() or time.time()-(path/SESSION).stat().st_mtime<3600:
                continue
            data=_metadata(path)
            if data and _exited(data["pid"],False):
                _retire(path)
        except (OSError,ValueError,RuntimeError):
            continue

# Persist only filament assignments, never whole per-tab configuration files.
FILAMENT_KEYS=("filament_presets","filament_colors","filament_multi_colors","filament_color_types")
def palette(config,name):
    return next((row for row in config.get("orca_presets",[]) if isinstance(row,dict) and row.get("machine")==name),{})
def is_material(k):
    return k.startswith(("filament","flush_")) or k=="extruder_ams_count"
def remember_materials(config, root):
    name=config.get("presets",{}).get("machine")
    if not name or not isinstance(name,str):return
    state={k:config["app"][k] for k in FILAMENT_KEYS if isinstance(config.get("app",{}).get(k),list)}
    state["slots"]={k:v for k,v in config.get("presets",{}).items() if k.startswith("filament")}
    state["machine"]=name
    state["palette"]={k:v for k,v in palette(config,name).items() if is_material(k)}
    if not state["palette"] and not any(state["slots"].values()) and not state.get("filament_presets"):return
    directory=root/"materials"
    directory.mkdir(exist_ok=True)
    target=directory/(hashlib.sha256(name.encode()).hexdigest()+".json")
    tmp=target.with_suffix("."+str(os.getpid())+".tmp")
    try:
        tmp.write_text(json.dumps(state),encoding="utf-8")
        os.replace(tmp,target)
    finally:
        tmp.unlink(missing_ok=True)

def select_materials(config,name,root):
    if config["presets"].get("machine")==name:return
    try:
        state=json.loads((root/"materials"/(hashlib.sha256(name.encode()).hexdigest()+".json")).read_text("utf-8"))
        if not isinstance(state,dict) or not isinstance(state.get("slots"),dict):state={}
    except (OSError,ValueError):state={}
    saved=state.get("palette")
    if state.get("machine")==name and isinstance(saved,dict) and saved.get("filament"):
        row=palette(config,name)
        if not row:
            row={"machine":name}
            config.setdefault("orca_presets",[]).append(row)
        for k in list(row):
            if is_material(k):row.pop(k)
        row.update({k:v for k,v in saved.items() if is_material(k)})
    for k in list(config["presets"]):
        if k.startswith("filament"):config["presets"].pop(k)
    for k,v in state.get("slots",{}).items():
        if k.startswith("filament"):config["presets"][k]=v
    for k in FILAMENT_KEYS:
        config["app"].pop(k,None)
        if isinstance(state.get(k),list):config["app"][k]=state[k]

def prepare(source, name, account=""):
    source = Path(source)
    raw = (source / "OrcaSlicer.conf").read_text(encoding="utf-8-sig")
    config, _ = json.JSONDecoder().raw_decode(raw)
    app = config["app"]
    app.update(single_instance=False, sync_user_preset=False, show_splash_screen=False)
    if app.get("mcp_enabled") in (True, "true", "1"):
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
            listener.bind(("127.0.0.1", 0))
            app["mcp_port"] = str(listener.getsockname()[1])
    config.pop("recent", None)
    root = Path(os.environ.get("ORCA_PLUS_SESSION_ROOT",source.parent / "PrinterTabs"))
    root.mkdir(exist_ok=True, parents=True)
    root=root.resolve(strict=True)
    remember_materials(config,root)
    # Also look at live peer tabs, without sharing writable config or presets.
    peers=[]
    for peer in root.glob("project-*"):
        try:
            meta=_metadata(peer)
            if meta and Path(meta["source"])==source.resolve() and meta["pid"]>0 and not _exited(meta["pid"],False):
                file=peer/"OrcaSlicer.conf"
                data,_=json.JSONDecoder().raw_decode(file.read_text(encoding="utf-8-sig"))
                if data["presets"]["machine"]==name:peers.append((file.stat().st_mtime_ns,data))
        except (KeyError,ValueError,TypeError,OSError):pass
    if peers:
        peer=max(peers,key=lambda v:v[0])[1]
        remember_materials(peer,root)
    select_materials(config,name,root)
    config["presets"]["machine"]=name
    target = Path(tempfile.mkdtemp(prefix="project-",dir=root))
    _record(target,source.resolve(strict=True))
    # Orca supports cache-only vendor bundles. Never share writable profile files.
    (target/"system").mkdir()
    copies=[]
    for cache in (source/"system").glob("*.opc"):
        if cache.is_file() and cache.stat().st_size:
            copies.append((cache,target/"system"/cache.name))
    # Reuse the installed PLUS network runtime, never an account/session file.
    if config["app"].get("installed_networking"):
        version = str(config["app"].get("network_plugin_version", ""))
        binaries = {"agora_rtc_sdk.dll", "BambuSource.dll", "libagora-ffmpeg.dll",
                    "libagora-soundtouch.dll", "libaosl.dll", "live555.dll"}
        if version and all(c in "0123456789." for c in version):
            binaries.add("bambu_networking_"+version+".dll")
        has_network=False
        for item in (source/"plugins").glob("*.dll"):
            if item.name in binaries and item.is_file() and item.resolve().parent == (source/"plugins").resolve():
                (target/"plugins").mkdir(exist_ok=True)
                copies.append((item,target/"plugins"/item.name))
                has_network |= item.name.startswith("bambu_networking_")
        if not has_network:
            config["app"]["installed_networking"] = False
    copy_enabled_plugins(source, target, account, copies)
    for folder in ("user", "printers"):
        src = source / folder
        if src.is_dir():
            resolved = src.resolve()
            # Thumbnail and backup directories can contain thousands of files.
            # Enumerate each profile directory once and copy only preset formats.
            for parent,dirs,names in os.walk(src):
                root_path=Path(parent)
                dirs[:]=[d for d in dirs if (root_path/d).resolve().is_relative_to(resolved)]
                out=target / root_path.relative_to(source)
                items=[root_path/n for n in names if n.lower().endswith((".json",".info",".ini"))]
                if not items:continue
                out.mkdir(parents=True,exist_ok=True)
                for item in items:
                    if item.is_file() and (not item.is_symlink() or item.resolve().is_relative_to(resolved)):
                        copies.append((item,out/item.name))
    # Copies are independent; finish every write before launching the new editor.
    if len(copies)>8:
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=4) as pool:
            list(pool.map(lambda pair: shutil.copy2(*pair), copies))
    else:
        for pair in copies:
            shutil.copy2(*pair)
    body = json.dumps(config, ensure_ascii=False, indent="\t")
    checksum = hashlib.md5(body.encode(),usedforsecurity=False).hexdigest().upper()
    (target/"OrcaSlicer.conf").write_text(body+"\n# MD5 checksum "+checksum+"\n",encoding="utf-8")
    return target

if __name__=="__main__":
    if sys.argv[1]=="--watch":
        path=Path(sys.argv[2])
        if _owned(path):
            watch(path,int(sys.argv[3]))
        sys.exit(0)
    if sys.argv[1]=="--prepare":
        source, preset = sys.argv[2:4]
        dest = prepare(source,preset,sys.argv[4] if len(sys.argv)>4 else "")
        sys.stdout.buffer.write(str(dest.resolve()).encode("utf-8"))
        sys.exit(0)
    exe, source, group, preset = sys.argv[1:]
    work = prepare(source,preset)
    env = dict(os.environ, ORCA_PLUS_SESSION_ROOT=str(work.parent), ORCA_PLUS_GROUP=group,
               ORCA_PLUS_PRESET=preset)
    status=subprocess.call([exe,"--datadir",str(work)],cwd=Path(exe).parent,env=env,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    _retire(work.resolve())
    sys.exit(status)
