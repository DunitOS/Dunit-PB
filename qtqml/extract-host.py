import ctypes as C,sys,stat,os
from pathlib import Path,PurePosixPath
lib=C.CDLL("libarchive.so.13")
def f(name,restype,argtypes):
    x=getattr(lib,name);x.restype=restype;x.argtypes=argtypes;return x
vp=C.c_void_p; cp=C.c_char_p
new=f("archive_read_new",vp,[]); filt=f("archive_read_support_filter_all",C.c_int,[vp]); fmt=f("archive_read_support_format_7zip",C.c_int,[vp])
op=f("archive_read_open_filename",C.c_int,[vp,cp,C.c_size_t]); nxt=f("archive_read_next_header",C.c_int,[vp,C.POINTER(vp)])
name=f("archive_entry_pathname",cp,[vp]); link=f("archive_entry_symlink",cp,[vp]); mode=f("archive_entry_mode",C.c_int,[vp]); size=f("archive_entry_size",C.c_longlong,[vp])
data=f("archive_read_data",C.c_ssize_t,[vp,vp,C.c_size_t]); skip=f("archive_read_data_skip",C.c_int,[vp]); err=f("archive_error_string",cp,[vp]); free=f("archive_read_free",C.c_int,[vp])
a=new()
def ck(v):
    if v!=0: raise RuntimeError(f"libarchive {v}: {err(a)}")
ck(filt(a));ck(fmt(a));ck(op(a,os.fsencode(sys.argv[1]),65536)); e=vp()
if len(sys.argv)!=4 or sys.argv[3] not in ("qtbase","qtdeclarative","icu"):raise RuntimeError("archive destination profile")
destination=Path(sys.argv[2]).resolve()
profile=sys.argv[3]
buf=C.create_string_buffer(1024*1024)
written=0; symlinks=[]
for _ in range(100000):
    r=nxt(a,C.byref(e))
    if r==1:break
    ck(r); pathname=name(e).decode(); path=PurePosixPath(pathname); typ=mode(e)
    if path.is_absolute() or '..' in path.parts:raise RuntimeError("unsafe archive entry")
    parts=path.parts[path.parts.index('gcc_64')+1:] if 'gcc_64' in path.parts else path.parts
    if not parts:ck(skip(a));continue
    rel=PurePosixPath(*parts)
    if profile=="icu":
        take=(len(parts)==1 and parts[0].startswith(("libicudata","libicui18n","libicuuc")))
    else:
        take=(parts[0]=='libexec' and len(parts)==2 and parts[1].startswith('qml')) or (len(parts)>=3 and parts[:2]==('lib','cmake') and parts[2].startswith('Qt6') and parts[2].endswith('Tools')) or (len(parts)==2 and parts[0]=='lib' and parts[1].startswith(('libQt6Core','libQt6Network','libQt6Qml','libQt6Gui')) and '.so' in parts[1])
        if profile=="qtdeclarative":
            take=take or (len(parts)==2 and parts[0]=="bin" and parts[1].startswith("qml"))
    if not take or stat.S_ISDIR(typ):
        ck(skip(a));continue
    dest=destination/rel
    dest.parent.mkdir(parents=True,exist_ok=True)
    if stat.S_ISLNK(typ):
        target=link(e).decode()
        if '/' in target or target in ('','.','..'): raise RuntimeError(f"unapproved link {target}")
        symlinks.append((dest,target));ck(skip(a));continue
    if not stat.S_ISREG(typ): raise RuntimeError("unexpected type")
    if size(e)>100*1024*1024: raise RuntimeError("single entry exceeds bound")
    written+=size(e)
    if written>500*1024*1024: raise RuntimeError("extraction exceeds bound")
    if dest.exists(): raise RuntimeError(f"destination exists {dest}")
    with dest.open('wb') as out:
        while True:
            n=data(a,buf,len(buf))
            if n==0:break
            if n<0: raise RuntimeError(err(a))
            out.write(buf.raw[:n])
    os.chmod(dest,typ&0o777)
for dest,target in symlinks: dest.symlink_to(target)
free(a)
if destination: print("extracted bytes",written)
