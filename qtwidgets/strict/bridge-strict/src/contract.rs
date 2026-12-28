use core::mem::{align_of, size_of};

// Native window DIM_MAX; native module cross-checks this against the source
// protocol when built (see private header version contract).
pub const MAX_DIMENSION: u32 = 4096;
pub const MAX_BYTES: usize = MAX_DIMENSION as usize * MAX_DIMENSION as usize * 4;
pub const ERR_INVALID: i32 = -22;
pub const ERR_ACCESS: i32 = -13;
pub const ERR_BUSY: i32 = -16;
pub const ERR_PIPE: i32 = -32;
pub const ERR_UNSUPPORTED: i32 = -95;
pub const ERR_IO: i32 = -5;

pub const QPA_NONE: u32 = 0;
pub const QPA_RESIZE: u32 = 1;
pub const QPA_INPUT: u32 = 2;
pub const QPA_CLOSE: u32 = 3;
pub const QPA_SCREEN: u32 = 4;
/// An actual internal event was consumed, with no external UI action.
pub const QPA_INTERNAL: u32 = 5;
// Versioned private multi-window event kinds. Legacy C structures and exports
// remain unchanged; the Qt plugin must explicitly select the new ABI.
pub const MULTI_SCREEN:u32=1;
pub const MULTI_RESIZE:u32=2;
pub const MULTI_GEOMETRY:u32=3;
pub const MULTI_CLOSE:u32=4;
pub const MULTI_POINTER_ENTER:u32=5;
pub const MULTI_POINTER_LEAVE:u32=6;
pub const MULTI_POINTER_MOTION:u32=7;
pub const MULTI_POINTER_BUTTON:u32=8;
pub const MULTI_POINTER_AXIS:u32=9;
pub const MULTI_KEY_ENTER:u32=10;
pub const MULTI_KEY_LEAVE:u32=11;
pub const MULTI_KEY:u32=12;
pub const MULTI_TEXT:u32=13;
pub const MULTI_TEXT_MAX:usize=160;

#[repr(C)]
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub struct QpaMultiEvent {
    pub surface:u64,
    pub time_ns:u64,
    pub kind:u32,
    pub value:u32,
    pub x:i32,
    pub y:i32,
    pub modifiers:u32,
    pub flags:u32,
    pub size:QpaSize,
    pub geometry:QpaRect,
    pub screen:QpaScreen,
    pub scale_milli:u32,
    pub text_len:u32,
    pub text:[u8;MULTI_TEXT_MAX],
    pub reserved:u32,
}
impl Default for QpaMultiEvent {
    fn default()->Self {
        Self{surface:0,time_ns:0,kind:0,value:0,x:0,y:0,modifiers:0,flags:0,
            size:QpaSize::default(),geometry:QpaRect::default(),screen:QpaScreen::default(),
            scale_milli:0,text_len:0,text:[0;MULTI_TEXT_MAX],reserved:0}
    }
}


#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct QpaSize {
    pub width: u32,
    pub height: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct QpaRect {
    pub x: i32,
    pub y: i32,
    pub width: u32,
    pub height: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct QpaScreen {
    pub screen: QpaRect,
    pub work_area: QpaRect,
    pub scale_milli: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct QpaEvent {
    pub kind: u32,
    pub input_kind: u32,
    pub x: i32,
    pub y: i32,
    pub value: u32,
    pub size: QpaSize,
    pub screen: QpaScreen,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(crate) struct RasterLayout {
    pub needed_words: usize,
    pub stride_words: usize,
}

pub(crate) fn size_valid(width: u32, height: u32) -> bool {
    (1..=MAX_DIMENSION).contains(&width) && (1..=MAX_DIMENSION).contains(&height)
}

pub(crate) fn pointer_ok<T>(pointer: *const T, count: usize) -> bool {
    let addr = pointer as usize;
    if addr == 0 || !addr.is_multiple_of(align_of::<T>()) {
        return false;
    }
    count.checked_mul(size_of::<T>())
        .is_some_and(|bytes| bytes <= isize::MAX as usize && addr.checked_add(bytes).is_some())
}

pub(crate) fn layout(
    pointer: *const u32,
    bytes: usize,
    width: u32,
    height: u32,
    stride_bytes: usize,
) -> Result<RasterLayout, i32> {
    if !size_valid(width,height) || bytes > MAX_BYTES ||
        !bytes.is_multiple_of(4) || !stride_bytes.is_multiple_of(4) {
        return Err(ERR_INVALID);
    }
    let stride_words = stride_bytes / 4;
    if stride_words < width as usize || stride_words > MAX_DIMENSION as usize {
        return Err(ERR_INVALID);
    }
    let needed_words = (height as usize - 1)
        .checked_mul(stride_words)
        .and_then(|n| n.checked_add(width as usize))
        .ok_or(ERR_INVALID)?;
    if needed_words > bytes / 4 || !pointer_ok(pointer, needed_words) {
        return Err(ERR_INVALID);
    }
    Ok(RasterLayout { needed_words, stride_words })
}

/// Session state never returns to Fresh, including open failure/close.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(crate) enum Phase { Fresh, Initialized, Connected, Open, Multi, Consumed }
impl Phase {
    pub(crate) fn require(self, wanted: Self) -> Result<(), i32> {
        if self == wanted {
            Ok(())
        } else if self == Self::Consumed {
            Err(ERR_PIPE)
        } else {
            Err(ERR_INVALID)
        }
    }
}

#[cfg(test)]
mod tests {
    #[test]
    fn multi_event_has_exact_layout(){
        use core::mem::{align_of,offset_of,size_of};
        use super::QpaMultiEvent as E;
        assert_eq!(size_of::<E>(),272);
        assert_eq!(align_of::<E>(),8);
        assert_eq!(offset_of!(E,kind),16);
        assert_eq!(offset_of!(E,size),40);
        assert_eq!(offset_of!(E,geometry),48);
        assert_eq!(offset_of!(E,screen),64);
        assert_eq!(offset_of!(E,text),108);
        assert_eq!(offset_of!(E,reserved),268);
    }

    use super::*;
    #[test]
    fn exact_padded_layout_without_last_padding() {
        let pixels = [0u32; 14];
        assert_eq!(layout(pixels.as_ptr(),56,4,3,20),Ok(RasterLayout{needed_words:14,stride_words:5}));
        assert_eq!(layout(pixels.as_ptr(),52,4,3,20),Err(ERR_INVALID));
        assert_eq!(layout(pixels.as_ptr(),56,4,3,15),Err(ERR_INVALID));
        assert_eq!(layout(pixels.as_ptr(),56,4,3,12),Err(ERR_INVALID));
    }
    #[test]
    fn dimensions_total_alignment_and_overflow() {
        let p = 4usize as *const u32;
        for (len,w,h,stride) in [(0,0,1,4),(4,1,0,4),(4,4097,1,4),(4,1,4097,4),
            (4,1,1,usize::MAX),(usize::MAX,1,1,4),(3,1,1,4),(4,1,1,16388)] {
            assert_eq!(layout(p,len,w,h,stride),Err(ERR_INVALID));
        }
        assert_eq!(layout(core::ptr::null(),4,1,1,4),Err(ERR_INVALID));
        assert_eq!(layout(5usize as *const u32,4,1,1,4),Err(ERR_INVALID));
        assert_eq!(layout((usize::MAX-3) as *const u32,4,1,1,4),Err(ERR_INVALID));
        assert_eq!(layout(p,MAX_BYTES,4096,4096,16384),Ok(RasterLayout{needed_words:MAX_BYTES/4,stride_words:4096}));
        assert!(!pointer_ok::<QpaEvent>(core::ptr::null(),1));
    }
    #[test]
    fn c_layout() {
        assert_eq!(size_of::<QpaSize>(), 8);
        assert_eq!(size_of::<QpaRect>(), 16);
        assert_eq!(size_of::<QpaScreen>(), 36);
        assert_eq!(size_of::<QpaEvent>(), 64);
        assert_eq!(core::mem::offset_of!(QpaEvent,screen), 28);
    }
    #[test]
    fn consumed_is_permanent() {
        for p in [Phase::Fresh,Phase::Initialized,Phase::Connected,Phase::Open] {
            assert_eq!(p.require(p),Ok(()));
            assert_eq!(Phase::Consumed.require(p),Err(ERR_PIPE));
        }
        assert_eq!(Phase::Connected.require(Phase::Open),Err(ERR_INVALID));
        assert_eq!(Phase::Open.require(Phase::Connected),Err(ERR_INVALID));
    }
}
