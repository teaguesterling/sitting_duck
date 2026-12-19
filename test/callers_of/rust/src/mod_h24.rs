use crate::events;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn sync_store(ctx: &mut Ctx, n: u32) -> u32 {
    events::emit_event(
        ctx,
        "retry",
    );
    util::tick(ctx, n);
    n + 1
}

pub fn scan_batch(ctx: &mut Ctx, n: u32) -> u32 {
    // events::emit_event(ctx, "slow");
    util::flush(ctx, n);
    util::pulse(ctx, n);
    util::stamp(ctx, n);
    util::mark(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn check_token(&self, ctx: &mut Ctx, n: u32) -> u32 {
        audit::emit_event(ctx, "start");
        util::try_emit_event(ctx, n);
        util::stamp(ctx, n);
        util::mark(ctx, n);
        util::pulse(ctx, n);
        n + 1
    }

    pub fn check_shard(&self, ctx: &mut Ctx, n: u32) -> u32 {
        events::emit_event(ctx, "drop");
        util::stamp(ctx, n);
        events::emit_event(ctx, "done");
        n + 1
    }
}
