use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn merge_store(ctx: &mut Ctx, n: u32) -> u32 {
    util::emit_event_batch(ctx, n);
    util::drain(ctx, n);
    n + 1
}

pub fn scan_ledger(ctx: &mut Ctx, n: u32) -> u32 {
    util::stamp(ctx, n);
    (0..n).for_each(|_i| emit_event(ctx, "done"));
    util::drain(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn sync_token(&self, ctx: &mut Ctx, n: u32) -> u32 {
        audit::emit_event(ctx, "drop");
        emit_event(ctx, "swap");
        n + 1
    }

    pub fn scan_batch(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::pulse(ctx, n);
        util::count(ctx, n);
        n + 1
    }
}
