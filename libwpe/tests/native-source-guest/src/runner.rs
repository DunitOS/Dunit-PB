#![no_std]
#![no_main]
//! Fixed, non-installing source fixture. No arbitrary recipes or grants.
extern crate alloc;
use alloc::format;
use libdunit as d;
const CLANG:&str="/app/clang";
const AR:&str="/app/llvm-ar";
const ENV:[&str;2]=["PATH=/app:/system/bin","TMPDIR=/tmp"];
const UNITS:[&str;13]=["alloc","input-xkb","key-unicode","pasteboard","process","renderer-backend-egl","renderer-host","version","view-backend","gamepad","loader-static","pasteboard-generic","pasteboard-noop"];
fn child(tag:&str,path:&str,args:&[&str])->Result<(),&'static str>{
 let raw=d::process::spawn_args_env(path,args,&ENV);
 if raw<=0{d::println(&format!("WPE_NATIVE_SPAWN_FAIL {tag} {raw}"));return Err("spawn")}
 let id=raw as u32;let mut status=d::WaitStatus::empty();let mut result=d::wait(id,&mut status);
 if result==d::EAGAIN{
  let event=d::wait_set::wait(&[d::wait_set::Interest::process(id,0)],&mut[d::wait_set::Event::default()],180_000_000_000);
  if matches!(event,Ok(n) if n!=0){result=d::wait(id,&mut status)}
 }
 if result==d::EAGAIN{
  let _=d::kill(id);let _=d::wait_set::wait(&[d::wait_set::Interest::process(id,0)],&mut[d::wait_set::Event::default()],5_000_000_000);let _=d::wait(id,&mut status);return Err("deadline")
 }
 if result!=id as isize||!status.exited()||status.code!=0{d::println(&format!("WPE_NATIVE_CHILD_FAIL {tag} pid={id} wait={result} code={}",status.code));return Err("child")}
 d::println(&format!("WPE_NATIVE_STEP {tag} pid={id} exited=0 reaped=1"));Ok(())
}
fn compile(tag:&str)->Result<(),&'static str>{let response=format!("@/wpe-rsp/{tag}.rsp");child(tag,CLANG,&[CLANG,&response])}
fn fresh(path:&str)->Result<(),&'static str>{let mut st=d::FileStat::default();if d::stat(path,&mut st)==d::ENOENT{Ok(())}else{Err("output not fresh")}}
fn run()->Result<(),&'static str>{
 if d::argc()!=2{return Err("usage")}
 match d::arg(1){
  Some("smoke")=>{fresh("/tmp/link-smoke")?;compile("link-smoke")?;child("smoke-execute","/tmp/link-smoke",&["/tmp/link-smoke"])?;return Ok(())},
  Some("build")=>{},
  _=>return Err("usage")
 }
 for unit in UNITS{fresh(&format!("/tmp/{unit}.o"))?;}
 for p in ["/tmp/libwpe-1.0.a","/tmp/wpe_probe.o","/tmp/pasteboard_probe.o","/tmp/wpe_probe","/tmp/pasteboard_probe"]{fresh(p)?;}
 for unit in UNITS{compile(unit)?;}
 child("archive",AR,&[AR,"@/wpe-rsp/archive.rsp"])?;
 child("archive-list",AR,&[AR,"t","/tmp/libwpe-1.0.a"])?;
 for tag in ["wpe_probe","pasteboard_probe"]{
  compile(tag)?;compile(&format!("{tag}-link"))?;
  let path=format!("/tmp/{tag}");child(&format!("{tag}-execute"),&path,&[&path])?;
 }
 child("audit","/app/wpe-native-audit",&["/app/wpe-native-audit"])?;
 d::println("WPE_NATIVE_BUILD_PASS 13 upstream objects, archive, 2 executed probes, audited"); Ok(())
}
#[panic_handler]fn panic(_: &core::panic::PanicInfo<'_>)->!{d::exit(2)}
#[no_mangle]pub extern "C" fn _start(argc:usize,argv:d::RawArgv,envp:d::RawEnvp)->!{
 d::init_runtime(argc,argv,envp);if let Err(e)=run(){d::println(&format!("WPE_NATIVE_BUILD_FAILED {e}"));d::exit(1)} d::exit(0)
}
