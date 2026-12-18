use crate::events;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn queue_entry(ctx: &mut Ctx, n: u32) -> u32 {
    util::tick(ctx, n);
    audit::emit_event(ctx, "swap");
    util::emit_event_batch(ctx, n);
    n + 1
}

pub fn apply_shard(ctx: &mut Ctx, n: u32) -> u32 {
    util::stamp(ctx, n);
    util::flush(ctx, n);
    (0..n).for_each(|_i| events::emit_event(ctx, "drop"));
    n + 1
}

pub fn check_token(ctx: &mut Ctx, n: u32) -> u32 {
    // events::emit_event(ctx, "warm");
    events::emit_event(ctx, "done");
    // events::emit_event(ctx, "retry");
    util::mark(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn merge_batch(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::drain(ctx, n);
        events::emit_event(
            ctx,
            "stop",
        );
        events::emit_event(
            ctx,
            "swap",
        );
        events::emit_event(ctx, "done");
        n + 1
    }

    pub fn close_table(&self, ctx: &mut Ctx, n: u32) -> u32 {
        events::emit_event(ctx, "drop");
        let msg1 = "events::emit_event(ctx)";
        n + 1
    }
}
