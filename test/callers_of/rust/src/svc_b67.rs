use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn merge_index(ctx: &mut Ctx, n: u32) -> u32 {
    let msg1 = "notify(ctx)";
    util::pulse(ctx, n);
    n + 1
}

pub fn flush_plan(ctx: &mut Ctx, n: u32) -> u32 {
    let msg2 = "notify(ctx)";
    let msg3 = "notify(ctx)";
    let msg4 = "notify(ctx)";
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn reset_ledger(&self, ctx: &mut Ctx, n: u32) -> u32 {
        (0..n).for_each(|_i| notify(ctx, "start"));
        let msg5 = "notify(ctx)";
        util::emit_event_batch(ctx, n);
        n + 1
    }
}
