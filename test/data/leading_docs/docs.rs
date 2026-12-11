//! Crate docs belong to the module, not to MAX_BUF.
/// The largest buffer we allocate.
/// A second line of docs.
pub const MAX_BUF: usize = 4096;

/// Parse a number.
#[inline]
pub fn parse(s: &str) -> u32 {
    s.parse().unwrap()
}

/// A blank line separates this comment from the struct.

pub struct Point {
    x: i32,
}

impl Point {
    /// Make one.
    fn new(x: i32) -> Self {
        Point { x }
    }
}

fn first() {} // trailing comment stays with first
fn second() {}
