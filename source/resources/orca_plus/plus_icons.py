from pathlib import Path
import sys, os, re, hashlib, socket, ipaddress, urllib.request, urllib.parse, tempfile
from html.parser import HTMLParser
from concurrent.futures import ThreadPoolExecutor

brands = dict(pair.split('=',1) for pair in """
bbl=bambulab.com snapmaker=www.snapmaker.com prusa=www.prusa3d.com creality=www.creality.com
anycubic=www.anycubic.com elegoo=www.elegoo.com sovol=www.sovol3d.com qidi=qidi3d.com
flashforge=www.flashforge.com ultimaker=ultimaker.com voron=vorondesign.com
ratrig=ratrig.com anker=www.ankermake.com artillery=www.artillery3d.com
flsun=flsun3d.com biqu=biqu.equipment comgrow=www.comgrow.com geeetech=www.geeetech.com
raise3d=www.raise3d.com kingroon=kingroon.com phrozen=phrozen3d.com
lulzbot=lulzbot.com tronxy=www.tronxy3d.com wanhao=www.wanhao3dprinter.com
dremel=www.dremel.com eryone=eryone3d.com voxelab=www.voxelab3dp.com
twotrees=www.twotrees3dofficial.com longer=www.longer3d.com 
afinia=afinia.com cubicon=www.3dcubicon.com felixprinters=www.felixprinters.com
peopoly=peopoly.net tiertime=www.tiertime.com re3d=re3d.org
""".split())

def validate(url):
    p=urllib.parse.urlsplit(url)
    if p.scheme!='https' or p.port not in (443,None) or p.username or not p.hostname:
        raise ValueError()
    if any(not ipaddress.ip_address(a[4][0]).is_global for a in socket.getaddrinfo(p.hostname,443)):
        raise ValueError()

class Redirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self,req,fp,code,msg,headers,newurl):
        validate(newurl)
        return super().redirect_request(req,fp,code,msg,headers,newurl)

def read(url):
    validate(url)
    with urllib.request.build_opener(Redirect()).open(url,timeout=4) as f:
        return f.read(524288), f.url

class Icons(HTMLParser):
    def __init__(self):
        super().__init__()
        self.links=[]
    def handle_starttag(self,tag,attrs):
        a=dict(attrs)
        if tag=='link' and 'icon' in (a.get('rel') or '').lower() and a.get('href'):
            sizes=[int(x) for x in re.findall(r'\b(\d{1,4})x\d+',a.get('sizes') or '',re.I)]
            large='apple-touch' in a['rel'].lower()
            size=max(sizes or [180 if large else 0])
            self.links.append((a['href'],size))

def priority(link):
    href,size=link
    path=urllib.parse.urlsplit(href).path.lower()
    return (path.endswith('.svg'), 0<size<32, not path.endswith('.png'), -min(size,256))

def fetch_job(arg):
    if not arg.startswith('--hq='):
        return fetch(arg)
    key=arg[5:]
    if not re.fullmatch('[a-z0-9][a-z0-9.-]{0,150}',key) or '..' in key: return
    done=cache/(key+'.hq')
    if done.exists(): return
    # An offline launch must not permanently mark a low-res icon as upgraded.
    if fetch(key,True): done.touch()

def fetch(key,upgrade=False):
    if not re.fullmatch('[a-z0-9][a-z0-9.-]{0,150}',key) or '..' in key: return
    host=brands.get(key,key)
    if '.' not in host: return
    root='https://'+host+'/'
    # Reuse the original plugin's public site icons without reading its browser data.
    legacy=Path(os.environ.get("LOCALAPPDATA",""))/"OrcaTabs"/"favicons"
    for url in (() if upgrade else (root,root.rstrip("/"))):
        old=legacy/(hashlib.sha256(url.encode()).hexdigest().upper()+".png")
        if old.is_file() and old.stat().st_size<=524288:
            image=old.read_bytes()
            if image.startswith(bytes.fromhex("89504e470d0a1a0a")):
                (cache/(key+".png")).write_bytes(image)
                return
    links=['favicon.ico']
    try:
        body,root=read(root)
        parser=Icons()
        parser.feed(body.decode('utf8','ignore'))
        links=list(dict.fromkeys(url for url,size in sorted(parser.links,key=priority)))[:5]+links
    except Exception: pass
    for link in links:
        try:
            raw,_=read(urllib.parse.urljoin(root,link))
            if raw.startswith(b'\x89PNG\r\n\x1a\n'):
                if len(raw)<24 or max(int.from_bytes(raw[n:n+4],'big') for n in (16,20))>1024: continue
                if upgrade and min(int.from_bytes(raw[n:n+4],'big') for n in (16,20))<32: continue
                ext='.png'
            elif raw.startswith(b'\0\0\1\0'):
                count=int.from_bytes(raw[4:6],'little')
                if not count or len(raw)<6+16*count: continue
                if upgrade and max(min(raw[n] or 256,raw[n+1] or 256) for n in range(6,6+16*count,16))<32: continue
                ext='.ico'
            else: continue
            with tempfile.NamedTemporaryFile(dir=cache,delete=False) as out:
                out.write(raw)
            os.replace(out.name,cache/(key+ext))
            return True
        except Exception: pass

if __name__=='__main__':
    cache=Path(sys.argv[1])
    cache.mkdir(parents=True,exist_ok=True)
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(fetch_job,sys.argv[2:]))
