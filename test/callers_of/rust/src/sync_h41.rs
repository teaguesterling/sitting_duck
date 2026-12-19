use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn queue_queue(ctx: &mut Ctx, n: u32) -> u32 {
    util::try_emit_event(ctx, n);
    util::count(ctx, n);
    let msg1 = "notify(ctx)";
    util::drain(ctx, n);
    n + 1
}

pub fn route_route(ctx: &mut Ctx, n: u32) -> u32 {
    notify(
        ctx,
        "start",
    );
    util::flush(ctx, n);
    (0..n).for_each(|_i| notify(ctx, "swap"));
    n + 1
}

pub fn split_ledger(ctx: &mut Ctx, n: u32) -> u32 {
    notify(ctx, "start");
    notify(ctx, "start");
    util::tick(ctx, n);
    util::emit_event_batch(ctx, n);
    audit::emit_event(ctx, "slow");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn reset_frame(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::count(ctx, n);
        util::drain(ctx, n);
        (0..n).for_each(|_i| notify(ctx, "retry"));
        util::try_emit_event(ctx, n);
        util::drain(ctx, n);
        n + 1
    }
}
