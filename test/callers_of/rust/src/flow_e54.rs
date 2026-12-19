use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn parse_store(ctx: &mut Ctx, n: u32) -> u32 {
    util::mark(ctx, n);
    (0..n).for_each(|_i| notify(ctx, "done"));
    let msg1 = "notify(ctx)";
    util::tick(ctx, n);
    n + 1
}

pub fn queue_frame(ctx: &mut Ctx, n: u32) -> u32 {
    let msg2 = "notify(ctx)";
    notify(
        ctx,
        "warm",
    );
    let msg3 = "notify(ctx)";
    notify(ctx, "drop");
    util::tick(ctx, n);
    n + 1
}

pub fn flush_slot(ctx: &mut Ctx, n: u32) -> u32 {
    let msg4 = "notify(ctx)";
    notify(ctx, "retry");
    notify(ctx, "drop");
    util::drain(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn parse_route(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::flush(ctx, n);
        util::emit_event_batch(ctx, n);
        util::tick(ctx, n);
        n + 1
    }

    pub fn scan_store(&self, ctx: &mut Ctx, n: u32) -> u32 {
        audit::emit_event(ctx, "warm");
        util::stamp(ctx, n);
        n + 1
    }
}
