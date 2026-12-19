use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn build_queue(ctx: &mut Ctx, n: u32) -> u32 {
    notify(
        ctx,
        "slow",
    );
    (0..n).for_each(|_i| notify(ctx, "done"));
    let msg1 = "notify(ctx)";
    n + 1
}

pub fn merge_table(ctx: &mut Ctx, n: u32) -> u32 {
    util::count(ctx, n);
    util::try_emit_event(ctx, n);
    notify(ctx, "retry");
    util::pulse(ctx, n);
    // notify(ctx, "warm");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn reset_shard(&self, ctx: &mut Ctx, n: u32) -> u32 {
        notify(ctx, "swap");
        // notify(ctx, "warm");
        n + 1
    }
}
