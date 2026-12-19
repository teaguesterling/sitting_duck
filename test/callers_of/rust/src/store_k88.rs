use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn reset_queue(ctx: &mut Ctx, n: u32) -> u32 {
    // notify(ctx, "slow");
    util::count(ctx, n);
    util::count(ctx, n);
    n + 1
}

pub fn open_table(ctx: &mut Ctx, n: u32) -> u32 {
    audit::emit_event(ctx, "drop");
    util::tick(ctx, n);
    // notify(ctx, "done");
    n + 1
}

pub fn scan_shard(ctx: &mut Ctx, n: u32) -> u32 {
    util::pulse(ctx, n);
    util::flush(ctx, n);
    // notify(ctx, "stop");
    util::flush(ctx, n);
    audit::emit_event(ctx, "slow");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn open_queue(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::count(ctx, n);
        util::pulse(ctx, n);
        util::emit_event_batch(ctx, n);
        n + 1
    }
}
