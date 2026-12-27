use crate::contract::*;
use core::{cell::UnsafeCell, sync::atomic::{AtomicBool,AtomicUsize,Ordering}, time::Duration};
use dunit::window::{PixelFormat,ProtocolEvent,ScreenInfo,Window,WindowConnection,WindowEvent};

struct State {
    phase: Phase,
    connection: Option<WindowConnection>,
    window: Option<Window>,
}
impl State {
    const fn fresh() -> Self {
        Self { phase: Phase::Fresh, connection: None, window: None }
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
            Phase::Fresh=>Err(ERR_INVALID),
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

#[panic_handler]
fn panic(info:&core::panic::PanicInfo<'_>)->!{
    dunit::__private::panic(info)
}
