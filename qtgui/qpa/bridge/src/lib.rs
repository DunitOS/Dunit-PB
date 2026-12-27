//! Private C QPA bridge. Nothing here changes the public SDK ABI or GUI wire.
#![cfg_attr(target_os = "none", no_std)]

mod contract;
pub use contract::*;

#[cfg(target_os = "none")]
mod native;
