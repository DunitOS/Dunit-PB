#![no_std]
#![no_main]
//! Private witness: reads only fixed volatile outputs, checks ELF and emits hashes.
extern crate alloc;
use alloc::{format, string::String};
use core::fmt::Write;
use dunit_tls_core::crypto::sha256;
use libdunit as d;
const OBJECTS:[&str;15]=["alloc","gamepad","input-xkb","key-unicode","loader-static","pasteboard","pasteboard-generic","pasteboard-noop","process","renderer-backend-egl","renderer-host","version","view-backend","wpe_probe","pasteboard_probe"];
const EXEC:[&str;2]=["wpe_probe","pasteboard_probe"];
fn line(s:String)->Result<(),()>{if d::write_stdout(&s)==s.len() as isize{Ok(())}else{Err(())}}
fn hex(b:&[u8])->String{let mut o=String::new();for x in b{write!(o,"{x:02x}").unwrap();}o}
fn u16at(b:&[u8],o:usize)->Result<u16,()>{Ok(u16::from_le_bytes(b.get(o..o+2).ok_or(())?.try_into().map_err(|_|())?))}
fn u32at(b:&[u8],o:usize)->Result<u32,()>{Ok(u32::from_le_bytes(b.get(o..o+4).ok_or(())?.try_into().map_err(|_|())?))}
fn u64at(b:&[u8],o:usize)->Result<u64,()>{Ok(u64::from_le_bytes(b.get(o..o+8).ok_or(())?.try_into().map_err(|_|())?))}
fn elf(b:&[u8],kind:u16)->Result<(),()>{
 if !b.starts_with(b"\x7fELF\x02\x01\x01")||u16at(b,16)?!=kind||u16at(b,18)?!=62||u32at(b,20)?!=1||u16at(b,52)?!=64{return Err(())}
 if kind==1 {if u64at(b,24)?!=0||u16at(b,58)?!=64||u16at(b,60)?==0{return Err(())}return Ok(())}
 let start=usize::try_from(u64at(b,32)?).map_err(|_|())?;let n=u16at(b,56)? as usize;if n==0||n>128||u16at(b,54)?!=56||u64at(b,24)?==0{return Err(())}
 let mut rx=false;let mut rw=false;let mut stack=false;
 for i in 0..n {let o=start.checked_add(i*56).ok_or(())?;let p=b.get(o..o+56).ok_or(())?;let t=u32at(p,0)?;let f=u32at(p,4)?;
  if t==2||t==3||(t==1&&(f&3)==3){return Err(())}
  if t==1&&f&1!=0{rx=true} if t==1&&f&2!=0{rw=true} if t==0x6474e551&&f&1==0{stack=true}
 }
 if rx&&rw&&stack{Ok(())}else{Err(())}
}
fn checked(name:&str,kind:u16)->Result<(),()>{
 let path=format!("/tmp/{name}");let mut st=d::FileStat::default();
 if d::stat(&path,&mut st)!=0||st.file_type!=d::FILE_TYPE_FILE||st.size==0||st.size>4*1024*1024{return Err(())}
 let b=d::read_binary_checked(&path,4*1024*1024).map_err(|_|())?;if b.len()!=st.size as usize{return Err(())}
 if kind==0{if !b.starts_with(b"!<arch>\n"){return Err(())}}else{elf(&b,kind)?}
 line(format!("WPE_NATIVE_FILE {name} {} {} kind={kind}\n",b.len(),hex(&sha256(&b))))?;Ok(())
}
fn run()->Result<(),()>{
 for obj in OBJECTS {checked(&format!("{obj}.o"),1)?;}
 checked("libwpe-1.0.a",0)?;
 for exe in EXEC{checked(exe,2)?;}
 line(String::from("WPE_NATIVE_AUDIT_END 18 files\n"))?;
 Ok(())
}
#[panic_handler]fn panic(_: &core::panic::PanicInfo<'_>)->!{d::exit(2)}
#[no_mangle]pub extern "C" fn _start(argc:usize,argv:d::RawArgv,envp:d::RawEnvp)->!{
 d::init_runtime(argc,argv,envp);
 if d::argc()!=1||run().is_err(){d::println("WPE_NATIVE_AUDIT_FAILED");d::exit(1)} d::exit(0)
}
