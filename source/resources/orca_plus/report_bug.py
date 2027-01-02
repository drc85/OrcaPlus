"""Orca PLUS on-demand issue composer. Nothing leaves the machine on startup."""
import base64
import concurrent.futures
import http.client
import importlib.util
import json
import os
from pathlib import Path
import platform
import re
import sys
import tempfile
import webbrowser
import zipfile
from urllib.parse import urlencode

REPO = "drc85/OrcaPlus"
URL = "https://github.com/" + REPO


def redact(s):
    s = re.sub(r'(?im)^.*(?:auth|secret|key|token|password|bearer|cookie|session|serial|userid|email|address|device.id|access.code|signature|login|credential|gh[pousr]_|github_pat_|AIza|sk-|://|@|[a-z]:[\\/]|\\\\|/home/|/Users/).*$', '[private line removed]', s)
    s = re.sub(r'(?i)\b(?:[0-9a-f]{0,4}:){2,}[0-9a-f:]*\b|\b(?:\d+\.){3}\d+\b|[\w-]{25,}', '[redacted]', s)
    for name in (os.getenv('USERNAME'),os.getenv('COMPUTERNAME')):
        if name and len(name)>2:
            s = re.sub(re.escape(name), '[private]', s, flags=re.I)
    return s


def log_excerpt(profile):
    try:
        log=max((Path(profile)/'log').glob('*.log*'),key=lambda f:f.stat().st_mtime)
        with log.open('rb') as f:
            f.seek(max(0,log.stat().st_size-96000))
            lines=f.read().decode('utf8','replace').splitlines()
        selected=[line[:600] for line in lines if re.search(r'error|warn|failed|exception|fatal',line,re.I)]
        return redact('\n'.join(selected[-15:]))[-4000:] or 'No recent warning or error lines.'
    except (OSError,ValueError):
        return 'No log available.'


def api(path,token,body=None):
    con=http.client.HTTPSConnection('api.github.com',timeout=18)
    headers={'User-Agent':'Orca-PLUS-Report','Accept':'application/vnd.github+json'}
    if token: headers['Authorization']='Bearer '+token
    try:
        con.request('GET' if body is None else 'POST',path,None if body is None else json.dumps(body).encode(),headers)
        r=con.getresponse()
        if r.status not in (200,201):
            raise RuntimeError('GitHub HTTP %d. Check repository access and Issues permissions.'%r.status)
        return json.loads(r.read(3000000))
    finally:
        con.close()


def search(title,token):
    q='repo:'+REPO+' is:issue '+' '.join(re.findall(r'\w{3,}',title)[:5])
    return api('/search/issues?'+urlencode({'q':q,'per_page':5}),token)['items']


def send(title,body,token):
    if not token: raise RuntimeError('An Issues write token is required for direct submission.')
    return api('/repos/'+REPO+'/issues',token,{'title':title,'body':body,'labels':['bug']})['html_url']


def copy_attachments(hwnd,paths):
    # CF_HDROP lets the browser receive real files without exposing paths in the issue URL.
    import ctypes as c
    import struct
    payload=struct.pack('<IiiII',20,0,0,0,1)+('\0'.join(str(p.resolve(strict=True)) for p in paths)+'\0\0').encode('utf-16le')
    kernel,user=c.windll.kernel32,c.windll.user32
    kernel.GlobalAlloc.restype=kernel.GlobalLock.restype=user.SetClipboardData.restype=c.c_void_p
    block=c.c_void_p(kernel.GlobalAlloc(2,len(payload)))
    if not block:raise OSError()
    try:
        ptr=kernel.GlobalLock(block)
        if not ptr:raise OSError()
        c.memmove(ptr,payload,len(payload))
        kernel.GlobalUnlock(block)
        if not user.OpenClipboard(c.c_void_p(hwnd)):raise OSError()
        try:
            if not user.EmptyClipboard() or not user.SetClipboardData(15,block):raise OSError()
            block=None
        finally:user.CloseClipboard()
    finally:
        if block:kernel.GlobalFree(block)


def _confirm_button(tk, parent, caption, action, font, height, primary=False):
    """Keep Tk's native mouse press, release and space-key behaviour."""
    w=max(100,font.measure(caption)+38)
    h=height
    r=min(9,h//3)
    base=parent.cget('bg')
    normal=('#ffba76','#fb7896') if primary else ('#45454e','#45454e')
    hover=('#ffc990','#ff90a9') if primary else ('#585862','#585862')

    def artwork(colors,focused):
        image=tk.PhotoImage(master=parent,width=w,height=h)
        image.put(base,to=(0,0,w,h))
        ends=[tuple(bytes.fromhex(c[1:])) for c in colors]
        for x in range(w):
            dx=max(0,r-min(x,w-1-x))
            inset=round(r-(r*r-dx*dx)**0.5)
            shade='#%02x%02x%02x'%tuple(round(a+(b-a)*x/(w-1)) for a,b in zip(*ends))
            if focused:
                image.put('#ffb47c',to=(x,inset,x+1,h-inset))
                if x<2 or x>=w-2:continue
                inset+=2
            image.put(shade,to=(x,inset,x+1,h-inset))
        return image

    idle,hot,focus=artwork(normal,False),artwork(hover,False),artwork(normal,True)
    ink='#19191e' if primary else '#f7f7fa'
    btn=tk.Button(parent,text=caption,font=font,command=action,image=idle,compound='center',
                  bg=base,activebackground=base,fg=ink,activeforeground=ink,relief='flat',
                  bd=0,padx=0,pady=0,highlightthickness=0,takefocus=True,cursor='hand2')
    btn.bind('<Enter>',lambda e:btn.configure(image=hot))
    btn.bind('<Leave>',lambda e:btn.configure(image=focus if btn.focus_get()==btn else idle))
    btn.bind('<FocusIn>',lambda e:btn.configure(image=focus))
    btn.bind('<FocusOut>',lambda e:btn.configure(image=idle))
    return btn


def main(info,folder):
    import tkinter as tk
    from tkinter import filedialog,scrolledtext
    spec=importlib.util.spec_from_file_location('bridge',Path(__file__).with_name('ask_orca_bridge.py'))
    bridge=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(bridge)
    context={'plus_profile':info['profile'],'plus_pid':info['pid']}
    root=tk.Tk()
    root.title('Orca PLUS   /   Report Bug')
    root.geometry('860x710')
    root.minsize(720,580)
    bg='#242429'
    field='#33333b'
    accent='#ff987c'
    root.configure(bg=bg)
    root.option_add('*Font',('Segoe UI',10))
    tasks=concurrent.futures.ThreadPoolExecutor(max_workers=1)
    pending=False
    def panel(parent):
        return tk.Frame(parent,bg=bg)
    def label(parent,text):
        return tk.Label(parent,text=text,bg=bg,fg='#ececef',anchor='w')
    def button(parent,text,action,primary=False):
        return tk.Button(parent,text=text,bg=accent if primary else '#454550',fg='#17171c' if primary else 'white',
            command=action,relief='flat',bd=0,padx=10,pady=5,activebackground='#ffa986',cursor='hand2')
    def entry(parent,secret=False):
        return tk.Entry(parent,show='*' if secret else '',bg=field,fg='white',insertbackground='white',relief='flat')
    def editor(parent,height):
        return scrolledtext.ScrolledText(parent,height=height,width=32,bg=field,fg='white',insertbackground='white',wrap='word',relief='flat',padx=9,pady=7,undo=True)
    top=panel(root);top.pack(fill='x',padx=16,pady=10)
    label(top,'REPORT BUG     /     '+REPO).pack(side='left')
    button(top,'Close',root.destroy).pack(side='right')
    status=label(root,'Local draft. Review all text and images before sharing.')
    status.configure(fg=accent,wraplength=790,justify='left')
    status.pack(side='bottom',fill='x',padx=16,pady=8)
    def note(s):status.configure(text=s)
    def job(fn,callback):
        nonlocal pending
        if pending:return
        pending=True;note('Working…')
        future=tasks.submit(fn)
        def done():
            nonlocal pending
            if not future.done():root.after(100,done);return
            pending=False
            try:callback(future.result())
            except Exception as e:note(str(e) if type(e)==RuntimeError else 'Request failed. Check your connection before retrying.')
        done()
    def confirm(title,text,yes):
        from tkinter import font as tkfont
        previous=root.focus_get()
        win=tk.Toplevel(root)
        win.withdraw();win.title(title);win.transient(root);win.overrideredirect(True)
        face=win.face=tkfont.Font(root=win,family='Segoe UI',size=10,weight='bold')
        line=face.metrics('linespace')
        header=max(40,line+17)
        bh=max(34,line+14)
        footer=bh+26
        margin=16
        width=min(max(540,face.measure('0')*76+60),win.winfo_screenwidth()-36)
        rows=sum(1+face.measure(row)//max(1,width-75) for row in text.split('\n'))
        height=min(header+footer+max(4,min(19,rows+1))*line+30,win.winfo_screenheight()-70)
        x=root.winfo_rootx()+(root.winfo_width()-width)//2
        y=root.winfo_rooty()+(root.winfo_height()-height)//2
        win.geometry(f'{width}x{height}+{x}+{y}')
        transparent='#010203'
        try:win.attributes('-transparentcolor',transparent)
        except tk.TclError:transparent=bg
        shell=tk.Canvas(win,bg=transparent,highlightthickness=0,bd=0)
        shell.pack(fill='both',expand=True)
        def rounded(inset,bottom,color):
            a,b,r=inset,width-inset,10-inset
            shell.create_polygon(a+r,a,b-r,a,b,a,b,a+r,b,bottom-r,b,bottom,b-r,bottom,
                                 a+r,bottom,a,bottom,a,bottom-r,a,a+r,a,a,
                                 smooth=True,splinesteps=16,fill=color,outline='')
        rounded(0,height,'#ffac72')
        rounded(1,height-1,bg)
        rounded(1,header,'#494950')
        shell.create_rectangle(1,header-12,width-1,header,fill='#494950',outline='')
        title_x=margin
        try:
            shell.mark=tk.PhotoImage(master=win,file=str(Path(__file__).parent.parent/'images'/'OrcaSlicer_32px.png'))
            shell.create_image(24,header//2,image=shell.mark)
            title_x=46
        except tk.TclError:pass
        shell.create_text(title_x,header//2,text=title,font=face,fill='white',anchor='w')
        offset=[]
        def begin_drag(event):
            offset[:]=[event.x,event.y] if event.y<header else []
        def drag(event):
            if offset:win.geometry(f'+{event.x_root-offset[0]}+{event.y_root-offset[1]}')
        shell.bind('<ButtonPress-1>',begin_drag)
        shell.bind('<B1-Motion>',drag)
        view=editor(win,19)
        view.configure(bg=bg,highlightthickness=0,undo=False)
        view.insert('1.0',text);view.configure(state='disabled')
        view.place(x=margin,y=header+8,width=width-2*margin,height=height-header-footer-8)
        buttons=panel(win)
        buttons.place(x=margin,y=height-footer,width=width-2*margin,height=footer-1)
        def finish(accept=False):
            if win.winfo_exists():
                win.grab_release()
                win.destroy()
                if previous is not None and previous.winfo_exists():previous.focus_set()
                if accept:yes()
            return 'break'
        cancel=_confirm_button(tk,buttons,'Cancel',finish,face,bh)
        accept=_confirm_button(tk,buttons,title,lambda:finish(True),face,bh,True)
        cancel.pack(side='right',padx=(10,0));accept.pack(side='right')
        close=tk.Button(win,text='\u00d7',command=finish,font=('Segoe UI',14),bg='#494950',fg='white',
                        activebackground='#bd374a',activeforeground='white',relief='flat',bd=0,
                        highlightthickness=0,takefocus=False,cursor='hand2')
        close.place(x=width-39,y=(header-28)//2,width=30,height=28)
        win.protocol('WM_DELETE_WINDOW',finish)
        for key in ('<Escape>','<Alt-F4>'):win.bind(key,lambda event:finish())
        # Enter only consents when the primary button itself has keyboard focus.
        for key in ('<Return>','<KP_Enter>'):
            win.bind(key,lambda event:finish(event.widget==accept))
        win.deiconify();win.lift();win.update_idletasks();win.grab_set();cancel.focus_set()
    bottom=panel(root);bottom.pack(side='bottom',fill='x',padx=14,pady=4)
    form=panel(root);form.pack(fill='both',expand=True,padx=14)
    left=panel(form);left.pack(side='left',fill='both',expand=True,padx=4)
    right=panel(form);right.pack(side='right',fill='y',padx=5)
    label(left,'Title   /   Generated from your description if empty').pack(fill='x')
    title=entry(left);title.pack(fill='x',ipady=6,pady=4)
    label(left,'Issue preview   /   Edit in your language').pack(fill='x')
    draft=editor(left,18);draft.pack(fill='both',expand=True,pady=5)
    facts=redact('\n'.join([info['version'],platform.platform(),platform.machine()+' / '+str(os.cpu_count())+' logical CPUs',
        'Printer: '+info['printer'],'Page: '+info['tab'],'Tool: '+info['tool']]))
    draft.insert('1.0','## Bug Description\n\n\n## Steps to Reproduce\n\n\n## Expected Behavior\n\n\n## Actual Behavior\n\n\n## System Information\n'+facts+'\n\n## Screenshots\n\n\n## Relevant Logs\n'+log_excerpt(info['profile']))
    draft.mark_set('insert','2.0');draft.focus_set()
    label(right,'Local attachments').pack(fill='x')
    listing=tk.Listbox(right,bg=field,fg='white',width=29,height=5,relief='flat',exportselection=False)
    listing.pack(fill='x',pady=6)
    files=[]
    def add(path):
        if path not in files and path.suffix.lower() in ('.jpg','.jpeg','.png','.3mf'):
            files.append(path);listing.insert('end',path.name)
    if info.get('screenshot'):
        shot=folder/'Orca-PLUS.jpg'
        shot.write_bytes(base64.b64decode(info['screenshot']))
        add(shot)
    def attach():
        for path in filedialog.askopenfilenames(filetypes=[('Images or projects','*.png *.jpg *.jpeg *.3mf')]):add(Path(path))
    def selected():
        return listing.curselection()[0] if listing.curselection() else 0
    def remove():
        if files:
            i=selected();files.pop(i);listing.delete(i)
    def preview():
        if not files:return
        path=files[selected()]
        if path.suffix.lower()=='.3mf':
            try:
                with zipfile.ZipFile(path) as z:confirm('Close preview','\n'.join(z.namelist()[:120]),lambda:None)
            except (OSError,zipfile.BadZipFile):note('Could not inspect project.')
        else:os.startfile(str(path))
    for text,fn in [('Add image or 3MF',attach),('Preview selected',preview),('Remove selected',remove)]:
        button(right,text,fn).pack(fill='x',pady=2)
    hint=label(right,'Review screenshots for private data. Upload to GitHub opens an issue draft. Paste files with Ctrl+V before sending.')
    hint.configure(wraplength=210,justify='left');hint.pack(fill='x',pady=8)
    label(right,'GitHub token   /   optional').pack(fill='x')
    token=entry(right,True);token.pack(fill='x',ipady=5,pady=6)
    def body():return draft.get('1.0','end-1c').strip()
    def subject():
        first=next((x.strip() for x in body().split('## Steps')[0].splitlines() if x.strip() and not x.startswith('#')),'')
        return (title.get().strip() or first)[:110]
    def analyze():
        state=bridge.run(dict(context,type='ready'),folder)
        if not state.get('ready'):note('No AI connection. You can still submit a report.');return
        provider=state['provider']
        text=redact(body())[:18500]
        cmd=dict(context,type='analysis',provider=provider,text='Translate into a structured English issue. Identify hypotheses separately. Never invent steps or results.\n'+text)
        file=files[selected()] if files else None
        if file and file.suffix.lower() in ('.jpg','.jpeg') and file.stat().st_size<2900000:
            cmd['image']='data:image/jpeg;base64,'+base64.b64encode(file.read_bytes()).decode()
        else:file=None
        def append(result):
            draft.insert('end','\n\n## AI Analysis\n'+redact(result['text']))
            note('Analysis added. Check all claims before publishing.')
        confirm('Analyze with AI','Provider: '+provider+'\nJPEG: '+(file.name if file else 'None')+'\nNo project files.\n\n'+text,
                lambda:job(lambda:bridge.run(cmd,folder),append))
    button(right,'Analyze with AI',analyze).pack(fill='x',pady=6)
    def export():
        path=filedialog.asksaveasfilename(defaultextension='.md',initialfile='Orca-PLUS-report.md')
        if path:Path(path).write_text('# '+subject()+'\n\n'+body(),encoding='utf8')
    button(right,'Save report locally',export).pack(fill='x',pady=2)
    def publish(browser):
        name=redact(subject());content=redact(body());auth=token.get().strip()
        if not name:note('Add a description or title first.');return
        if not browser and not auth:note('Use the browser or provide a GitHub token with Issues write access.');return
        if not browser and files:note('Remove attachments for direct text submission or use the GitHub editor.');return
        def results(items):
            note('Search completed. Review the report and possible duplicates.')
            matches='\n'.join(i['html_url']+' '+i['title'] for i in items) or 'No matches returned.'
            def post():
                if browser:
                    params={'title':name,'labels':'bug','body':content}
                    url=URL+'/issues/new?'+urlencode(params)
                    if len(url)>7600:
                        root.clipboard_clear();root.clipboard_append(content);root.update()
                        url=URL+'/issues/new?'+urlencode({'title':name,'labels':'bug'})
                        note('Long report copied. Paste the text in GitHub, then use Copy files for attachments.')
                    elif files:copy_files()
                    else:note('Review and submit the draft in GitHub.')
                    if not webbrowser.open(url):note('Could not launch the browser. Check the default browser.')
                else:
                    def success(link):
                        note(link)
                        button(right,'Open submitted issue',lambda:webbrowser.open(link)).pack(fill='x')
                        direct.configure(state='disabled')
                    job(lambda:send(name,content,auth),success)
            confirm('Open GitHub editor' if browser else 'Publish issue',('Text and logs will appear in the browser URL and history. Paste attachments with Ctrl+V in GitHub.\n\n' if browser else '')+matches+'\n\n'+URL+'\n\n'+name+'\n\n'+content,post)
        def lookup():
            try:return search(name,auth)
            except Exception:
                if browser:return [{'html_url':'Search unavailable.','title':'Check existing issues in your browser.'}]
                raise
        confirm('Search GitHub','Send this title to GitHub to check for duplicates?\n\n'+name,lambda:job(lookup,results))
    def copy_files():
        if not files:note('No attachments.');return
        try:copy_attachments(root.winfo_id(),files)
        except OSError:note('Cannot copy files. Drag them from the screenshot folder or add manually.');return
        note('Click inside the GitHub description and press Ctrl+V to upload files. Keep this window open until the upload completes.')
    button(right,'Copy files',copy_files).pack(fill='x',pady=2)
    direct=button(bottom,'Submit text via API',lambda:publish(False))
    direct.pack(side='right')
    button(bottom,'Upload to GitHub',lambda:publish(True),True).pack(side='right',padx=8)
    button(bottom,'Show screenshot folder',lambda:os.startfile(str(folder))).pack(side='left')
    root.mainloop()
    tasks.shutdown(wait=False,cancel_futures=True)


if __name__=='__main__':
    with tempfile.TemporaryDirectory(prefix='OrcaReport-',ignore_cleanup_errors=True) as temp:
        main(json.loads(sys.stdin.buffer.readline()),Path(temp))
