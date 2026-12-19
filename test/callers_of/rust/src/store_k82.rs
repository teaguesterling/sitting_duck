use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn sync_frame(ctx: &mut Ctx, n: u32) -> u32 {
    audit::emit_event(ctx, "stop");
    util::try_emit_event(ctx, n);
    // emit_event(ctx, "warm");
    util::pulse(ctx, n);
    n + 1
}

pub fn close_cache(ctx: &mut Ctx, n: u32) -> u32 {
    (0..n).for_each(|_i| emit_event(ctx, "start"));
    let msg1 = "emit_event(ctx)";
    audit::emit_event(ctx, "done");
    util::emit_event_batch(ctx, n);
    util::emit_event_batch(ctx, n);
    n + 1
}

pub fn open_batch(ctx: &mut Ctx, n: u32) -> u32 {
    util::tick(ctx, n);
    util::touch(ctx, n);
    // emit_event(ctx, "slow");
    let msg2 = "emit_event(ctx)";
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn build_slot(&self, ctx: &mut Ctx, n: u32) -> u32 {
        (0..n).for_each(|_i| emit_event(ctx, "drop"));
        util::pulse(ctx, n);
        util::tick(ctx, n);
        n + 1
    }

    pub fn open_plan(&self, ctx: &mut Ctx, n: u32) -> u32 {
        // emit_event(ctx, "slow");
        util::flush(ctx, n);
        util::try_emit_event(ctx, n);
        emit_event(
            ctx,
            "retry",
        );
        let msg3 = "emit_event(ctx)";
        n + 1
    }
}
