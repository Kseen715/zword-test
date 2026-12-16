//! A small WebAssembly module (Rust, wasm32). No std, so the exports are
//! clean and the module is tiny. Fed to a decompiler as a .wasm file.
#![no_std]

use core::panic::PanicInfo;

#[panic_handler]
fn panic(_: &PanicInfo) -> ! {
    loop {}
}

#[no_mangle]
pub extern "C" fn fnv1a(ptr: *const u8, len: usize) -> u32 {
    let bytes = unsafe { core::slice::from_raw_parts(ptr, len) };
    bytes.iter().fold(0x811c9dc5u32, |hash, &byte| {
        (hash ^ byte as u32).wrapping_mul(16777619)
    })
}

#[no_mangle]
pub extern "C" fn collatz_steps(start: u64) -> u32 {
    let mut n = start;
    let mut steps = 0;
    while n > 1 {
        n = if n & 1 == 0 { n / 2 } else { 3 * n + 1 };
        steps += 1;
    }
    steps
}

#[no_mangle]
pub extern "C" fn gcd(mut a: u64, mut b: u64) -> u64 {
    while b != 0 {
        let rest = a % b;
        a = b;
        b = rest;
    }
    a
}

#[no_mangle]
pub extern "C" fn classify(value: i32) -> i32 {
    match value {
        i32::MIN..=-1 => -1,
        0 => 0,
        1..=9 => 1,
        10..=99 => 2,
        _ => 3,
    }
}
