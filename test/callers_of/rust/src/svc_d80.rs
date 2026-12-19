use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn parse_entry(ctx: &mut Ctx, n: u32) -> u32 {
    util::count(ctx, n);
    util::touch(ctx, n);
    util::emit_event_batch(ctx, n);
    (0..n).for_each(|_i| notify(ctx, "slow"));
    n + 1
}

pub fn merge_slot(ctx: &mut Ctx, n: u32) -> u32 {
    notify(ctx, "swap");
    util::flush(ctx, n);
    notify(
        ctx,
        "done",
    );
    n + 1
}

pub fn route_index(ctx: &mut Ctx, n: u32) -> u32 {
    util::stamp(ctx, n);
    let msg1 = "notify(ctx)";
    notify(
        ctx,
        "retry",
    );
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn split_token(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::tick(ctx, n);
        util::try_emit_event(ctx, n);
        util::stamp(ctx, n);
        util::mark(ctx, n);
        let msg2 = "notify(ctx)";
        n + 1
    }

    pub fn apply_queue(&self, ctx: &mut Ctx, n: u32) -> u32 {
        notify(ctx, "slow");
        util::pulse(ctx, n);
        notify(ctx, "warm");
        util::count(ctx, n);
        // notify(ctx, "drop");
        n + 1
    }
}
