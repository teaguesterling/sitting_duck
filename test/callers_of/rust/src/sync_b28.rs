use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn merge_slot(ctx: &mut Ctx, n: u32) -> u32 {
    util::stamp(ctx, n);
    util::flush(ctx, n);
    emit_event(
        ctx,
        "done",
    );
    n + 1
}

pub fn flush_frame(ctx: &mut Ctx, n: u32) -> u32 {
    (0..n).for_each(|_i| emit_event(ctx, "start"));
    emit_event(ctx, "slow");
    // emit_event(ctx, "retry");
    n + 1
}

pub fn open_ledger(ctx: &mut Ctx, n: u32) -> u32 {
    let msg1 = "emit_event(ctx)";
    util::tick(ctx, n);
    util::pulse(ctx, n);
    let msg2 = "emit_event(ctx)";
    let msg3 = "emit_event(ctx)";
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn merge_route(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::emit_event_batch(ctx, n);
        // emit_event(ctx, "drop");
        let msg4 = "emit_event(ctx)";
        n + 1
    }

    pub fn load_cache(&self, ctx: &mut Ctx, n: u32) -> u32 {
        emit_event(ctx, "done");
        util::drain(ctx, n);
        (0..n).for_each(|_i| emit_event(ctx, "slow"));
        n + 1
    }
}
