use crate::contract::*;
use core::{cell::UnsafeCell, sync::atomic::{AtomicBool,AtomicUsize,Ordering}, time::Duration};
use dunit::window::{PixelFormat,ProtocolEvent,ScreenInfo,Window,WindowConnection,WindowEvent};
use dunit::window::multi::{MultiEvent,MultiWindowConnection,PresentOutcome,RelatedRole};

struct State {
    phase: Phase,
    connection: Option<WindowConnection>,
    window: Option<Window>,
    multi:Option<MultiWindowConnection>,
}
impl State {
    const fn fresh() -> Self {
        Self { phase: Phase::Fresh, connection: None, window: None, multi:None }
    }
}

struct OwnerState(UnsafeCell<State>);
// SAFETY: every access to the non-Send GUI session is exclusively guarded by
// BUSY and limited to the native thread selected by one-time initialization.
// The owner id is never reset or reassigned.
unsafe impl Sync for OwnerState {}
static STATE: OwnerState = OwnerState(UnsafeCell::new(State::fresh()));
static BUSY: AtomicBool = AtomicBool::new(false);
static OWNER: AtomicUsize = AtomicUsize::new(0);

struct Guard;
impl Guard {
    fn enter() -> Result<Self,i32> {
        BUSY.compare_exchange(false,true,Ordering::Acquire,Ordering::Relaxed)
            .map(|_|Self).map_err(|_|ERR_BUSY)
    }
}
impl Drop for Guard {
    fn drop(&mut self) { BUSY.store(false,Ordering::Release); }
}
fn native_tid() -> Result<usize,i32> {
    let n=libdunit::syscall0(libdunit::SYSCALL_GET_TID);
    if n < 0 { Err(n as i32) } else if n == 0 { Err(ERR_IO) } else { Ok(n as usize) }
}
fn error(e: dunit::Error) -> i32 { e.raw_os_error() as i32 }
fn status(result: Result<(),i32>) -> i32 { match result { Ok(())=>0,Err(e)=>e } }
fn with_owner<R>(f: impl FnOnce(&mut State)->Result<R,i32>)->Result<R,i32>{
    let tid=native_tid()?;
    let owner=OWNER.load(Ordering::Acquire);
    if owner==0 { return Err(ERR_INVALID); }
    if owner!=tid { return Err(ERR_ACCESS); }
    let _guard=Guard::enter()?;
    // SAFETY: this is the unique owner thread; Guard holds exclusive access.
    let state=unsafe { &mut *STATE.0.get() };
    f(state)
}
fn screen(info:ScreenInfo)->QpaScreen {
    QpaScreen {
        screen:QpaRect{x:info.screen.x,y:info.screen.y,width:info.screen.w,height:info.screen.h},
        work_area:QpaRect{x:info.work_area.x,y:info.work_area.y,width:info.work_area.w,height:info.work_area.h},
        scale_milli:info.scale_milli,
    }
}
fn qpa_size(window:&Window)->QpaSize{
    let (width,height)=window.size();
    QpaSize{width,height}
}

// This narrow Window/IPC/allocator path does not read the SDK argv/env
// globals. Select the QPA owner thread but do not retain loader pointers or
// alter musl/Qt environment state. No application main() hook is needed.
#[no_mangle]
pub extern "C" fn dunit_qpa_init()->i32{
    status((|| {
        let tid=native_tid()?;
        let _guard=Guard::enter()?;
        let owner=OWNER.load(Ordering::Acquire);
        if owner!=0 { return Err(if owner==tid { ERR_PIPE } else { ERR_ACCESS }); }
        // SAFETY: sole initialization before publishing OWNER.
        let state=unsafe { &mut *STATE.0.get() };
        state.phase=Phase::Initialized;
        OWNER.store(tid,Ordering::Release);
        Ok(())
    })())
}

/// Complete authenticated HELLO and obtain current desktop geometry before
/// creating a surface. A compositor without ScreenInfo cannot be used by QPA.
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_connect(output:*mut QpaScreen)->i32{
    if !pointer_ok(output.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        state.phase.require(Phase::Initialized)?;
        state.phase=Phase::Consumed; // attempted native bootstrap cannot retry
        let connection=Window::connect(PixelFormat::Xrgb8888).map_err(error)?;
        let info=connection.screen_info().ok_or(ERR_UNSUPPORTED)?;
        output.write(screen(info));
        state.connection=Some(connection);
        state.phase=Phase::Connected;
        Ok(())
    }))
}

/// Query the last authenticated native screen info, including before open.
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_query_screen(output:*mut QpaScreen)->i32{
    if !pointer_ok(output.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        let info=match state.phase{
            Phase::Connected=>state.connection.as_ref().and_then(|c|c.screen_info()),
            Phase::Open=>state.window.as_ref().and_then(|w|w.screen_info()),
            Phase::Consumed=>return Err(ERR_PIPE),
            _=>return Err(ERR_INVALID),
        }.ok_or(ERR_UNSUPPORTED)?;
        output.write(screen(info));
        Ok(())
    }))
}

#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_open(width:u32,height:u32,actual:*mut QpaSize)->i32{
    if !size_valid(width,height) || !pointer_ok(actual.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        state.phase.require(Phase::Connected)?;
        state.phase=Phase::Consumed;
        let connection=state.connection.take().ok_or(ERR_IO)?;
        let window=connection.create(width,height).map_err(error)?;
        actual.write(qpa_size(&window));
        state.window=Some(window);
        state.phase=Phase::Open;
        Ok(())
    }))
}

#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_query_size(output:*mut QpaSize)->i32{
    if !pointer_ok(output.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        state.phase.require(Phase::Open)?;
        let window=state.window.as_ref().ok_or(ERR_IO)?;
        output.write(qpa_size(window));
        Ok(())
    }))
}

// Receive polls with zero wait. A received Configure still uses native SDK's
// authenticated bounded AckConfigure exchange; no separate IPC receive.
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_next_event(output:*mut QpaEvent)->i32{
    if !pointer_ok(output.cast_const(),1){return ERR_INVALID;}
    match with_owner(|state|{
        let mut event=QpaEvent::default();
        if state.phase==Phase::Connected {
            let connection=state.connection.as_mut().ok_or(ERR_IO)?;
            if let Some(info)=connection.next_screen_info(Duration::ZERO).map_err(error)? {
                event.kind=QPA_SCREEN;
                event.screen=screen(info);
            }
            let delivered=i32::from(event.kind!=QPA_NONE);
            output.write(event);
            return Ok(delivered);
        }
        state.phase.require(Phase::Open)?;
        let window=state.window.as_mut().ok_or(ERR_IO)?;
        match window.next_event(Duration::ZERO).map_err(error)?{
            None=>{},
            Some(WindowEvent::Resized{width,height})=>{
                event.kind=QPA_RESIZE;
                event.size=QpaSize{width,height};
            }
            Some(WindowEvent::Input(input))=>{
                event.kind=QPA_INPUT;
                event.input_kind=u32::from(input.kind);
                event.x=input.x;event.y=input.y;event.value=input.value;
            }
            Some(WindowEvent::CloseRequested)=>event.kind=QPA_CLOSE,
            Some(WindowEvent::Protocol(ProtocolEvent::ScreenInfo(info)))=>{
                event.kind=QPA_SCREEN;
                event.screen=screen(info);
            }
            Some(WindowEvent::Protocol(_)|WindowEvent::Transfer(_))=>event.kind=QPA_INTERNAL,
        }
        let delivered=i32::from(event.kind!=QPA_NONE);
        output.write(event);
        Ok(delivered)
    }){Ok(n)=>n,Err(e)=>e}
}

// Caller owns a valid contiguous image allocation for the duration; byte_len
// and stride carry bounds, including optional last-row padding. The bridge
// does not retain the pointer, import caller storage, or expose shared buffers.
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_present(
    pixels:*const u32,bytes:usize,width:u32,height:u32,stride_bytes:usize,
)->i32{
    let layout=match layout(pixels,bytes,width,height,stride_bytes){Ok(v)=>v,Err(e)=>return e};
    match with_owner(|state|{
        state.phase.require(Phase::Open)?;
        let window=state.window.as_mut().ok_or(ERR_IO)?;
        // SAFETY: caller supplied mapped, readable, immutable image storage;
        // length, address arithmetic and alignment checked by layout().
        let source=core::slice::from_raw_parts(pixels,layout.needed_words);
        let presented=window.present_pixels(width,height,layout.stride_words,source).map_err(error)?;
        // 1 is an expected resize retry; 0 confirms FRAME_DONE.
        Ok(i32::from(!presented))
    }){Ok(n)=>n,Err(e)=>e}
}

#[no_mangle]
pub extern "C" fn dunit_qpa_close()->i32{
    status(with_owner(|state|{
        match state.phase {
            Phase::Fresh|Phase::Multi=>Err(ERR_INVALID),
            Phase::Consumed=>Err(ERR_PIPE),
            Phase::Initialized|Phase::Connected|Phase::Open=>{
                state.phase=Phase::Consumed;
                // One-time native session: disconnect through Window's
                // existing native close. No artificial surface is needed to
                // close a pre-surface connection.
                if let Some(connection)=state.connection.take(){connection.close().map_err(error)?;}
                if let Some(window)=state.window.take(){window.close().map_err(error)?;}
                Ok(())
            }
        }
    }))
}


// New namespace: a plugin cannot accidentally link an old single-window ABI.
// The existing owner/Busy guard still excludes a second process inbox.
#[no_mangle]
pub extern "C" fn dunit_qpa_multi_init()->i32 {dunit_qpa_init()}

#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_connect(output:*mut QpaScreen)->i32 {
    if !pointer_ok(output.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        state.phase.require(Phase::Initialized)?;
        state.phase=Phase::Consumed;
        let conn=MultiWindowConnection::connect(PixelFormat::Xrgb8888).map_err(error)?;
        let info=conn.screen_info().ok_or(ERR_UNSUPPORTED)?;
        if info.scale_milli!=1000{return Err(ERR_UNSUPPORTED);}
        output.write(screen(info));
        state.multi=Some(conn);
        state.phase=Phase::Multi;
        Ok(())
    }))
}
/// Related roles are opt-in at negotiation; a missing bit6 leaves ordinary
/// top-level surfaces available, and no related create may be attempted.
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_connect_related(output:*mut QpaScreen,related:*mut u32)->i32 {
    if !pointer_ok(output.cast_const(),1)||!pointer_ok(related.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        state.phase.require(Phase::Initialized)?;
        state.phase=Phase::Consumed;
        let conn=MultiWindowConnection::connect_with_related(PixelFormat::Xrgb8888).map_err(error)?;
        let info=conn.screen_info().ok_or(ERR_UNSUPPORTED)?;
        if info.scale_milli!=1000{return Err(ERR_UNSUPPORTED);}
        output.write(screen(info));related.write(u32::from(conn.supports_related()));
        state.multi=Some(conn);state.phase=Phase::Multi;
        Ok(())
    }))
}
/// The modal-capable candidate keeps multi+screen required, offers related
/// and modal independently, and makes both accepted bits explicit to Qt.
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_connect_modal(output:*mut QpaScreen,related:*mut u32,modal:*mut u32)->i32 {
    if !pointer_ok(output.cast_const(),1)||!pointer_ok(related.cast_const(),1)||!pointer_ok(modal.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        state.phase.require(Phase::Initialized)?;
        state.phase=Phase::Consumed;
        let conn=MultiWindowConnection::connect_with_modal(PixelFormat::Xrgb8888).map_err(error)?;
        let info=conn.screen_info().ok_or(ERR_UNSUPPORTED)?;
        if info.scale_milli!=1000{return Err(ERR_UNSUPPORTED);}
        output.write(screen(info));related.write(u32::from(conn.supports_related()));modal.write(u32::from(conn.supports_modal()));
        state.multi=Some(conn);state.phase=Phase::Multi;
        Ok(())
    }))
}
/// Offer optional scoped text clipboard on the same multi/screen session.
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_connect_clipboard(output:*mut QpaScreen,related:*mut u32,modal:*mut u32,clipboard:*mut u32)->i32 {
    if !pointer_ok(output.cast_const(),1)||!pointer_ok(related.cast_const(),1)||!pointer_ok(modal.cast_const(),1)||!pointer_ok(clipboard.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        state.phase.require(Phase::Initialized)?;
        state.phase=Phase::Consumed;
        let conn=MultiWindowConnection::connect_with_clipboard(PixelFormat::Xrgb8888).map_err(error)?;
        let info=conn.screen_info().ok_or(ERR_UNSUPPORTED)?;
        if info.scale_milli!=1000{return Err(ERR_UNSUPPORTED);}
        output.write(screen(info));related.write(u32::from(conn.supports_related()));modal.write(u32::from(conn.supports_modal()));clipboard.write(u32::from(conn.supports_clipboard()));
        state.multi=Some(conn);state.phase=Phase::Multi;
        Ok(())
    }))
}
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_clipboard_set(surface:u64,utf8:*const u8,len:usize)->i32 {
    if len>192{return libdunit::EFBIG as i32;}
    if !pointer_ok(utf8,len){return ERR_INVALID;}
    let bytes=core::slice::from_raw_parts(utf8,len);
    let text=match core::str::from_utf8(bytes){Ok(s) if !s.contains('\0')=>s,_=>return ERR_INVALID};
    status(with_owner(|state|{
        let conn=multi_state(state)?;
        if !conn.supports_clipboard(){return Err(ERR_UNSUPPORTED);}
        let id=conn.surface_id(surface).ok_or(ERR_INVALID)?;
        conn.set_clipboard_text(id,text).map_err(error)
    }))
}
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_clipboard_get(surface:u64,utf8:*mut u8,capacity:usize,written:*mut usize,present:*mut u32)->i32 {
    if capacity!=192||!pointer_ok(utf8.cast_const(),capacity)||!pointer_ok(written.cast_const(),1)||!pointer_ok(present.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        let conn=multi_state(state)?;
        if !conn.supports_clipboard(){return Err(ERR_UNSUPPORTED);}
        let id=conn.surface_id(surface).ok_or(ERR_INVALID)?;
        match conn.clipboard_text(id).map_err(error)? {
            Some(text)=>{
                if text.is_empty()||text.len()>capacity||text.contains('\0'){return Err(ERR_IO);}
                core::ptr::copy_nonoverlapping(text.as_ptr(),utf8,text.len());
                written.write(text.len());present.write(1);
            }
            None=>{written.write(0);present.write(0);}
        }
        Ok(())
    }))
}
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_open_related(parent:u64,role:u32,x:i32,y:i32,width:u32,height:u32,surface:*mut u64,actual:*mut QpaSize)->i32{
    if !size_valid(width,height)||!pointer_ok(surface.cast_const(),1)||!pointer_ok(actual.cast_const(),1){return ERR_INVALID;}
    let role=match role{1=>RelatedRole::Popup,2=>RelatedRole::Transient,3=>RelatedRole::WindowModal,4=>RelatedRole::ApplicationModal,_=>return ERR_INVALID};
    status(with_owner(|state|{
        let conn=multi_state(state)?;
        if !conn.supports_related(){return Err(ERR_UNSUPPORTED);}
        if matches!(role,RelatedRole::WindowModal|RelatedRole::ApplicationModal) && !conn.supports_modal(){return Err(ERR_UNSUPPORTED);}
        let parent=conn.surface_id(parent).ok_or(ERR_INVALID)?;
        let id=conn.create_related(parent,role,x,y,width,height).map_err(error)?;
        let (width,height)=conn.size(id).map_err(error)?;
        surface.write(id.raw());actual.write(QpaSize{width,height});
        Ok(())
    }))
}
fn multi_state(state:&mut State)->Result<&mut MultiWindowConnection,i32>{
    state.phase.require(Phase::Multi)?;
    state.multi.as_mut().ok_or(ERR_IO)
}
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_open(width:u32,height:u32,surface:*mut u64,actual:*mut QpaSize)->i32{
    if !size_valid(width,height)||!pointer_ok(surface.cast_const(),1)||!pointer_ok(actual.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        let conn=multi_state(state)?;
        let id=conn.create_top_level(width,height).map_err(error)?;
        let (width,height)=conn.size(id).map_err(error)?;
        surface.write(id.raw());actual.write(QpaSize{width,height});
        Ok(())
    }))
}
/// Scoped title update, UTF-8 bytes copied synchronously into the SDK
/// request. No caller buffer is retained and no unscoped title state.
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_set_title(surface:u64,utf8:*const u8,len:usize)->i32 {
    if len>160 || !pointer_ok(utf8,len){return ERR_INVALID;}
    let bytes=core::slice::from_raw_parts(utf8,len);
    let title=match core::str::from_utf8(bytes){Ok(s) if !s.contains('\0')=>s,_=>return ERR_INVALID};
    status(with_owner(|state|{
        let conn=multi_state(state)?;
        let id=conn.surface_id(surface).ok_or(ERR_INVALID)?;
        conn.set_title(id,title).map_err(error)
    }))
}
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_query_size(surface:u64,actual:*mut QpaSize)->i32{
    if !pointer_ok(actual.cast_const(),1){return ERR_INVALID;}
    status(with_owner(|state|{
        let conn=multi_state(state)?;
        let id=conn.surface_id(surface).ok_or(ERR_INVALID)?;
        let (width,height)=conn.size(id).map_err(error)?;
        actual.write(QpaSize{width,height});Ok(())
    }))
}
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_present(surface:u64,pixels:*const u32,bytes:usize,width:u32,height:u32,stride_bytes:usize)->i32{
    let layout=match layout(pixels,bytes,width,height,stride_bytes){Ok(v)=>v,Err(e)=>return e};
    match with_owner(|state|{
        let conn=multi_state(state)?;
        let id=conn.surface_id(surface).ok_or(ERR_INVALID)?;
        // SAFETY: immutable caller-owned mapped data; layout validated address,
        // alignment and final-row bounds. SDK copies to private new storage.
        let source=core::slice::from_raw_parts(pixels,layout.needed_words);
        Ok(match conn.present_pixels(id,width,height,layout.stride_words,source).map_err(error)?{
            PresentOutcome::Presented=>0,PresentOutcome::NeedsResize=>1,PresentOutcome::Retired=>2,
        })
    }){Ok(n)=>n,Err(e)=>e}
}
#[no_mangle]
pub extern "C" fn dunit_qpa_multi_destroy(surface:u64)->i32{
    status(with_owner(|state|{
        let conn=multi_state(state)?;
        let id=conn.surface_id(surface).ok_or(ERR_INVALID)?;
        conn.destroy(id).map_err(error)
    }))
}
#[no_mangle]
pub extern "C" fn dunit_qpa_multi_disconnect()->i32{
    status(with_owner(|state|{
        state.phase.require(Phase::Multi)?;
        state.phase=Phase::Consumed;
        state.multi.take().ok_or(ERR_IO)?.disconnect().map_err(error)
    }))
}
#[no_mangle]
pub unsafe extern "C" fn dunit_qpa_multi_next_event(output:*mut QpaMultiEvent)->i32{
    if !pointer_ok(output.cast_const(),1){return ERR_INVALID;}
    match with_owner(|state|{
        let conn=multi_state(state)?;
        let mut out=QpaMultiEvent::default();
        match conn.next_event(Duration::ZERO).map_err(error)? {
            None=>{output.write(out);return Ok(0);}
            Some(MultiEvent::Screen(info))=>{
                if info.scale_milli!=1000{return Err(ERR_UNSUPPORTED);}
                out.kind=MULTI_SCREEN;out.screen=screen(info);
            }
            Some(MultiEvent::Resized{surface,width,height})=>{
                out.surface=surface.raw();out.kind=MULTI_RESIZE;out.size=QpaSize{width,height};
            }
            Some(MultiEvent::Surface{surface,event})=>{
                out.surface=surface.raw();
                match event {
                    ProtocolEvent::RequestClose=>out.kind=MULTI_CLOSE,
                    ProtocolEvent::SurfaceGeometry(info)=>{
                        if info.scale_milli!=1000{return Err(ERR_UNSUPPORTED);}
                        out.kind=MULTI_GEOMETRY;
                        out.geometry=QpaRect{x:info.content.x,y:info.content.y,width:info.content.w,height:info.content.h};
                        out.scale_milli=info.scale_milli;out.flags=u32::from(info.mapped);
                    }
                    ProtocolEvent::PointerEnter{x,y}=>{out.kind=MULTI_POINTER_ENTER;out.x=x;out.y=y;}
                    ProtocolEvent::PointerLeave=>out.kind=MULTI_POINTER_LEAVE,
                    ProtocolEvent::PointerMotion{time_ns,x,y}=>{out.kind=MULTI_POINTER_MOTION;out.time_ns=time_ns;out.x=x;out.y=y;}
                    ProtocolEvent::PointerButton{time_ns,button,pressed}=>{out.kind=MULTI_POINTER_BUTTON;out.time_ns=time_ns;out.value=button;out.flags=pressed;}
                    ProtocolEvent::PointerAxis{time_ns,dx,dy}=>{out.kind=MULTI_POINTER_AXIS;out.time_ns=time_ns;out.x=dx;out.y=dy;}
                    ProtocolEvent::KeyEnter{modifiers}=>{out.kind=MULTI_KEY_ENTER;out.modifiers=modifiers;}
                    ProtocolEvent::KeyLeave=>out.kind=MULTI_KEY_LEAVE,
                    ProtocolEvent::Key{time_ns,usage,pressed,modifiers,repeat}=>{
                        if pressed>1||repeat>1{return Err(ERR_IO);}
                        out.kind=MULTI_KEY;out.time_ns=time_ns;out.value=usage;out.modifiers=modifiers;out.flags=pressed|(repeat<<1);
                    }
                    ProtocolEvent::TextInput{time_ns,text}=>{
                        if text.len()>MULTI_TEXT_MAX{return Err(ERR_IO);}
                        out.kind=MULTI_TEXT;out.time_ns=time_ns;out.text_len=text.len() as u32;
                        out.text[..text.len()].copy_from_slice(text.as_bytes());
                    }
                    _=>return Err(ERR_IO),
                }
            }
        }
        output.write(out);Ok(1)
    }){Ok(n)=>n,Err(e)=>e}
}

#[panic_handler]
fn panic(info:&core::panic::PanicInfo<'_>)->!{
    dunit::__private::panic(info)
}
