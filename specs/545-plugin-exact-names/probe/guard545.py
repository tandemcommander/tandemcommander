"""Feature 545: the Git Client's guard against real Git, without the program.

    python guard545.py <a copy of the Debug gitclient.spl, tcgitaskpass.exe beside it>

Calls the plug-in's own GcRun (the Debug export GcTest458Run) for rebase, --autostash, revert -m, commit, marked files and
ordinary repositories, with core.protectNTFS switched off and with its default. 'twin' is the user's file, 'twin.' the name
only Git knows. A row is "ok" when the run was refused, or ran, as wanted and 'twin' is what it was. The texts of the plug-in
are not loaded, so a refusal shows Windows' text of error 123. Works in %TEMP%\\tc545_guard and removes it at the end.
"""
import ctypes, os, shutil, subprocess, sys

B = os.path.join(os.environ["TEMP"], "tc545_guard").replace("\\", "/")
os.environ.update(GIT_CONFIG_GLOBAL='NUL',GIT_CONFIG_NOSYSTEM='1',GIT_AUTHOR_NAME='t',GIT_AUTHOR_EMAIL='t@t',GIT_COMMITTER_NAME='t',GIT_COMMITTER_EMAIL='t@t')
GIT=shutil.which('git')
def G(d,*a,inp=None,ok=True):
    r=subprocess.run([GIT,'-C',d,*a],capture_output=True,input=inp)
    if ok and r.returncode: raise Exception((a,r.stderr))
    return r.stdout.decode('utf8','replace').strip()
def ex(d,n): return '\\\\?\\'+os.path.abspath(d+'/x')[:-1]+n
def put(d,n,t): open(ex(d,n),'wb').write(t)
def get(d,n):
    try: return open(ex(d,n),'rb').read()
    except OSError: return None
def new(name,prot):
    d=B+'/'+name; os.makedirs(d); G(d,'init','-q','-b','main'); 
    if prot is not None: G(d,'config','core.protectNTFS',prot)
    G(d,'config','core.autocrlf','false'); G(d,'config','user.name','t'); G(d,'config','user.email','t@t'); return d
def dot(d,text=b'dotted'):
    h=G(d,'hash-object','-w','--stdin',inp=text); G(d,'-c','core.protectNTFS=false','update-index','--add','--cacheinfo','100644,%s,twin.'%h)
def undot(d): G(d,'-c','core.protectNTFS=false','update-index','--force-remove','twin.')
def cm(d,m): G(d,'-c','core.protectNTFS=false','commit','-q','-m',m); return G(d,'rev-parse','HEAD')
dll=ctypes.WinDLL(sys.argv[1]); fn=dll.GcTest458Run
fn.argtypes=[ctypes.c_wchar_p,ctypes.c_wchar_p,ctypes.c_int,ctypes.c_int,ctypes.c_wchar_p,ctypes.c_wchar_p,ctypes.c_char_p,ctypes.c_int]
def run(d,*a):
    buf=ctypes.create_string_buffer(200000)
    fn(GIT,d.replace('/','\\'),1,512,'\n'.join(a),'',buf,len(buf))
    t=buf.value.decode('utf8','replace'); st='started=1' in t.split('\n')[0]; e=t.split(' ')[0]
    n=[x for x in t.split() if x.startswith('gitprocesses=')][0]
    return ('ran '+e if st else 'REFUSED')+' '+n, t.split('message: ')[-1].strip().replace('\n',' | ')[:110] if 'message: ' in t else ''
def base(name,prot,ign=b'twin*\n'):
    d=new(name,prot); put(d,'.gitignore',ign); put(d,'one.txt',b'1\n2\n3\n'); G(d,'add','.'); cm(d,'base'); return d
def replay(name,prot,conflict=False):
    """main: c1 adds twin., c2 removes it (c0 conflicts first); up: another commit"""
    d=base(name,prot); G(d,'branch','up')
    if conflict: put(d,'one.txt',b'1\nmine\n3\n'); G(d,'add','one.txt'); cm(d,'c0')
    dot(d); cm(d,'c1'); undot(d); cm(d,'c2')
    G(d,'switch','-q','up'); put(d,'one.txt',b'1\nup\n3\n'); G(d,'add','one.txt'); cm(d,'up'); G(d,'switch','-q','main')
    put(d,'twin',b'USER'); return d
def tracked(name,prot,up=True):
    """twin. and twin in the index, twin edited, 'up' touches neither"""
    d=new(name,'false'); put(d,'one.txt',b'1\n'); put(d,'twin',b'plain'); G(d,'add','.'); dot(d); cm(d,'base'); G(d,'branch','up')
    c=G(d,'commit-tree',G(d,'rev-parse','HEAD^{tree}'),'-p','HEAD','-m','up'); G(d,'update-ref','refs/heads/up',c)
    put(d,'twin',b'USER WORK'); put(d,'one.txt',b'1\nmine\n')
    if prot is None: G(d,'config','--unset','core.protectNTFS')
    return d
rows=[]
def long_paths(on):
    # the bit IsLongPathAwareProcess of the process environment block, as Windows sets it from the manifest and LongPathsEnabled
    f=ctypes.windll.ntdll.RtlGetCurrentPeb; f.restype=ctypes.c_void_p; b=(ctypes.c_ubyte*4).from_address(f())
    b[3]=b[3]|0x80 if on and AWARE else b[3]&0x7f
AWARE=ctypes.windll.ntdll.RtlAreLongPathsEnabled()&1
def row(name,want,d,keep,*a):
    b=get(d,'twin'); r,m=run(d,*a); a2=get(d,'twin'); lost=a2!=b
    good=(want=='any' or (want=='refused')==r.startswith('REFUSED')) and not (lost and keep)
    print('%-4s %-44s %-32s twin %s -> %s %s'%('ok' if good else 'BAD',name,r,b,a2,m)); rows.append(good)
if __name__=='__main__':
    shutil.rmtree('\\\\?\\'+os.path.abspath(B),ignore_errors=True)
    for p in('false',None):
        q=p or 'default'; w='refused' if p else 'run'
        d=replay('rb'+q,p); row('rebase '+q,w,d,1,'rebase','--end-of-options','up')
        d=replay('pr'+q,p); G(d,'config','branch.main.remote','.'); G(d,'config','branch.main.merge','refs/heads/up'); row('pull --rebase '+q,w,d,1,'pull','--rebase')
        for how in('--continue','--skip','--abort'):
            d=replay('c'+how+q,p,True); G(d,'rebase','up',ok=False); put(d,'one.txt',b'x\n'); G(d,'add','one.txt')
            if how=='--continue': G(d,'commit','-q','-m','c0') # (else Git asks for the message first)
            row('rebase %s %s'%(how,q),w,d,1,'rebase',how)
        d=replay('ap'+q,p,True); G(d,'rebase','--apply','up',ok=False); put(d,'one.txt',b'x\n'); G(d,'add','one.txt'); row('rebase --apply, --continue '+q,w,d,1,'rebase','--continue')
        d=replay('cp'+q,p,True); L=G(d,'rev-list','--reverse','up..main').split(); G(d,'switch','-q','up'); G(d,'cherry-pick',*L,ok=False); put(d,'one.txt',b'x\n'); G(d,'add','one.txt'); row('cherry-pick --continue '+q,w,d,1,'cherry-pick','--continue')
        for n,a,cfg in(('merge --autostash',('merge','--no-edit','--no-ff','--autostash','--end-of-options','up'),None),('rebase --autostash',('rebase','--autostash','--end-of-options','up'),None),
                       ('pull --rebase, rebase.autoStash',('pull','--rebase'),'rebase.autoStash'),('merge, merge.autoStash',('merge','--no-ff','--no-edit','up'),'merge.autoStash')):
            d=tracked(n.replace(' ','').replace(',','')+q,p); G(d,'config','branch.main.remote','.'); G(d,'config','branch.main.merge','refs/heads/up')
            if cfg: G(d,'config',cfg,'true')
            row(n+' '+q,'refused',d,1,*a)
        # revert of a merge against the second parent
        d=base('rv'+q,p,b'x\n'); G(d,'switch','-q','-c','side'); put(d,'two.txt',b'2'); G(d,'add','two.txt'); s=cm(d,'side'); G(d,'switch','-q','main'); dot(d,b'same'); m=cm(d,'adds')
        t=G(d,'-c','core.protectNTFS=false','merge-tree','--write-tree',m,s); c=G(d,'commit-tree',t,'-p',m,'-p',s,'-m','merge'); G(d,'update-ref','refs/heads/main',c); G(d,'-c','core.protectNTFS=false','read-tree',c); put(d,'two.txt',b'2'); put(d,'twin',b'same')
        row('revert -m 2 '+q,w,d,1,'revert','--no-edit','-m','2',c)
        # marks
        for mark in('--skip-worktree','--assume-unchanged'):
            d=tracked('m'+mark+q,p); G(d,'-c','core.protectNTFS=false','update-index',mark,'twin.'); before=G(d,'ls-files','-s','twin.'); row('add -A %s %s'%(mark,q),'run',d,1,'add','-A'); print('      twin. kept:',G(d,'ls-files','-s','twin.')==before)
        # MERGE_AUTOSTASH brought back by a commit (made without the program)
        d=tracked('ma'+q,p); T=G(d,'rev-parse','HEAD^{tree}'); dot(d,b'aside'); T2=G(d,'-c','core.protectNTFS=false','write-tree'); G(d,'-c','core.protectNTFS=false','read-tree','HEAD')
        i=G(d,'commit-tree',T,'-p','HEAD','-m','i'); G(d,'update-ref','MERGE_AUTOSTASH',G(d,'commit-tree',T2,'-p','HEAD','-p',i,'-m','w')); row('commit, MERGE_AUTOSTASH has twin. '+q,w,d,1,'commit','--allow-empty','-m','x')
        # a file where Git makes a folder of 'dir./x' (review 3); raw = what Git does without the guard
        for name,a,ign in(('stash push',('stash','push'),b'x\n'),('stash push -u',('stash','push','--include-untracked'),b'x\n'),('reset --hard HEAD',('reset','--hard','HEAD'),b'x\n'),
                          ('reset --hard up',('reset','--hard','up'),b'x\n'),('switch',('switch','up'),b'twi*\n'),('merge',('merge','--no-edit','up'),b'twi*\n')):
            for raw in((True,False) if p else (False,)):
                d=base('f%d%s%s'%(raw,name.replace(' ',''),q),p,ign); h=G(d,'hash-object','-w','--stdin',inp=b'x'); idx=('-c','core.protectNTFS=false','update-index','--add','--cacheinfo','100644,%s,twin./x'%h)
                incoming=a[-1]=='up'
                if incoming: G(d,'switch','-q','-c','up')
                G(d,*idx); cm(d,'x')
                if incoming: G(d,'-c','core.protectNTFS=false','symbolic-ref','HEAD','refs/heads/main'); G(d,'-c','core.protectNTFS=false','read-tree','main')
                put(d,'twin',b'USER')
                if raw: subprocess.run([GIT,'-C',d,*a],capture_output=True); rows.append(get(d,'twin')!=b'USER'); print('%-4s raw Git, %-35s twin %s'%('ok' if rows[-1] else 'BAD',name,get(d,'twin')))
                else: row("'twin./x', %s %s"%(name,q),'refused' if p or not incoming else 'any',d,1,*a)
        # a change that follows a rename to 'twin.' (review 4)
        for name in('cherry-pick','revert','stash pop','lfs checkout'):
            for hit in(True,False):
                d=base('rn%s%s%s'%(name.replace(' ',''),hit,q),p); text=b''.join(b'line %d\n'%i for i in range(40)); put(d,'a.txt',text); G(d,'add','a.txt'); cm(d,'a')
                f='a.txt' if hit else 'one.txt'
                if name=='cherry-pick': G(d,'switch','-q','-c','side'); put(d,f,get(d,f)+b'more\n'); G(d,'add',f); a=['cherry-pick',cm(d,'side')]; G(d,'switch','-q','main')
                if name=='revert': put(d,f,get(d,f)+b'more\n'); G(d,'add',f); a=['revert','--no-edit',cm(d,'more')]; text=get(d,'a.txt')
                if name=='stash pop': put(d,f,get(d,f)+b'more\n'); G(d,'stash','push','-q'); a=['stash','pop']
                if name=='lfs checkout':
                    if not hit: continue
                    a=['lfs','checkout']
                G(d,'rm','-q','--cached','a.txt'); os.remove(ex(d,'a.txt')); dot(d,text); cm(d,'renamed'); put(d,'twin',text)
                row("%s of a file renamed to twin.%s %s"%(name,'' if hit else ': control',q),('refused' if p or name=='lfs checkout' else 'any') if hit else ('run' if p else 'any'),d,1,*a)
        # a new file that follows the rename of its folder to 'twin.' (review 5); raw = what Git does without the guard
        for name in('cherry-pick','stash pop','merge','rebase'):
            for raw in((True,False) if p else (False,)):
                d=base('dr%s%d%s'%(name.replace(' ',''),raw,q),p,b'x\n'); T=[b''.join(b'%d line %d\n'%(k,i) for i in range(40)) for k in range(3)]; os.makedirs(d+'/old')
                for k in range(3): put(d,'old\\a%d.txt'%k,T[k])
                G(d,'add','.'); cm(d,'old'); open(d+'/.git/info/exclude','a').write('b.txt\ntwin*\n')
                def rename():
                    G(d,'rm','-q','-r','--cached','old'); shutil.rmtree(d+'/old',ignore_errors=True)
                    for k in range(3): G(d,'-c','core.protectNTFS=false','update-index','--add','--cacheinfo','100644,%s,twin./a%d.txt'%(G(d,'hash-object','-w','--stdin',inp=T[k]),k))
                    return cm(d,'renamed')
                put(d,'old\\b.txt',b'NEW FROM GIT')
                if name=='stash pop': G(d,'add','-f','old/b.txt'); G(d,'stash','push','-q'); rename(); a=['stash','pop']
                elif name=='cherry-pick': G(d,'switch','-q','-c','side'); G(d,'add','-f','old/b.txt'); c=cm(d,'b'); G(d,'switch','-q','main'); rename(); a=['cherry-pick',c]
                else:
                    G(d,'add','-f','old/b.txt'); c=cm(d,'b'); G(d,'reset','-q','--soft','HEAD~1'); G(d,'rm','-q','--cached','old/b.txt'); u=rename(); G(d,'update-ref','refs/heads/up',u)
                    G(d,'-c','core.protectNTFS=false','read-tree',c); G(d,'update-ref','HEAD',c); G(d,'checkout-index','-a','-f'); a=['merge','--no-edit','up'] if name=='merge' else ['rebase','up']
                os.makedirs(d+'/twin',exist_ok=True); put(d,'twin\\b.txt',b'USER')
                if name in('cherry-pick','stash pop'):
                    for k in range(3): put(d,'twin\\a%d.txt'%k,T[k])
                if raw: rr=subprocess.run([GIT,'-C',d,*a],capture_output=True); m='raw Git, exit %d'%rr.returncode
                else: m=' '.join(run(d,*a))
                kept=get(d,'twin\\b.txt')==b'USER'; good=kept!=raw; rows.append(good); print('%-4s folder renamed, %s %s: %s; twin\\b.txt %s'%('ok' if good else 'BAD',name,q,m[:70],'kept' if kept else 'overwritten'))
        # the neighbour behind a path of more than 260 characters, in a program that is not aware of long paths
        d=base('lp'+q,p,b'twin*\n'); G(d,'config','core.longpaths','true'); deep='/'.join(['f'*50]*5); G(d,'switch','-q','-c','up'); h=G(d,'hash-object','-w','--stdin',inp=b'dotted')
        G(d,'-c','core.protectNTFS=false','update-index','--add','--cacheinfo','100644,%s,%s/twin.'%(h,deep)); cm(d,'x'); G(d,'-c','core.protectNTFS=false','symbolic-ref','HEAD','refs/heads/main'); G(d,'read-tree','main')
        os.makedirs(ex(d,deep.replace('/','\\'))); put(d,deep.replace('/','\\')+'\\twin',b'USER'); long_paths(False)
        r,m=run(d,'switch','up'); long_paths(True); good=r.startswith('REFUSED')==bool(p) and get(d,deep.replace('/','\\')+'\\twin')==b'USER'; rows.append(good); print('%-4s a long path, switch %s: %s'%('ok' if good else 'BAD',q,r))
        # a switch that goes into a submodule with a configuration of its own
        s=new('sm'+q,'false'); put(s,'.gitignore',b'twin*\n'); G(s,'add','.'); s0=cm(s,'s0'); dot(s); s1=cm(s,'s1'); G(s,'-c','core.protectNTFS=false','reset','-q','--soft',s0); undot(s)
        d=base('su'+q,p); G(d,'-c','protocol.file.allow=always','submodule','add','-q',s,'m'); G(d+'/m','config','core.protectNTFS','false'); cm(d,'sub'); G(s,'update-ref','refs/heads/x',s1); G(d+'/m','fetch','-q','origin','x')
        G(d,'switch','-q','-c','up'); G(d,'update-index','--cacheinfo','160000,%s,m'%s1); cm(d,'up'); G(d,'switch','-q','main'); G(d,'config','submodule.recurse','true'); put(d+'/m','twin',b'USER')
        r,m=run(d,'switch','up'); good=get(d+'/m','twin')==b'USER' and r.startswith('ran exit=1'); rows.append(good); print('%-4s submodule.recurse, switch %s: %s %s'%('ok' if good else 'BAD',q,r,m))
        d2=base('sc'+q,p); G(d2,'config','submodule.recurse','true'); G(d2,'branch','up'); row('control submodule.recurse '+q,'run',d2,1,'switch','up')
        # controls: ordinary repositories
        d=base('ct'+q,p); G(d,'branch','up'); put(d,'n.txt',b'n'); G(d,'add','n.txt'); cm(d,'n'); G(d,'switch','-q','up'); put(d,'u.txt',b'u'); G(d,'add','u.txt'); cm(d,'u'); G(d,'switch','-q','main'); put(d,'one.txt',b'changed'); put(d,'twin',b'USER')
        row('control rebase --autostash '+q,'run',d,1,'rebase','--autostash','--end-of-options','up'); row('control merge '+q,'run',d,1,'merge','--no-edit','up'); G(d,'add','-A'); row('control commit '+q,'run',d,1,'commit','-m','x')
        d=replay('cn'+q,p); os.remove(ex(d,'twin')); row('control replay, no neighbour '+q,'run' ,d,0,'rebase','--end-of-options','up')
    print(len(rows),'rows',rows.count(False),'BAD')
    subprocess.run(['cmd','/c','rd','/s','/q','\\\\?\\'+os.path.abspath(B)])
    sys.exit(rows.count(False))
