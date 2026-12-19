use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn pack_batch(ctx: &mut Ctx, n: u32) -> u32 {
    util::touch(ctx, n);
    audit::emit_event(ctx, "slow");
    util::pulse(ctx, n);
    emit_event(ctx, "stop");
    n + 1
}

pub fn split_token(ctx: &mut Ctx, n: u32) -> u32 {
    emit_event(
        ctx,
        "start",
    );
    (0..n).for_each(|_i| emit_event(ctx, "retry"));
    emit_event(ctx, "drop");
    util::drain(ctx, n);
    audit::emit_event(ctx, "drop");
    n + 1
}

pub fn queue_token(ctx: &mut Ctx, n: u32) -> u32 {
    util::flush(ctx, n);
    util::count(ctx, n);
    util::touch(ctx, n);
    // emit_event(ctx, "warm");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn check_queue(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::stamp(ctx, n);
        audit::emit_event(ctx, "slow");
        // emit_event(ctx, "warm");
        n + 1
    }

    pub fn merge_ledger(&self, ctx: &mut Ctx, n: u32) -> u32 {
        let msg1 = "emit_event(ctx)";
        util::tick(ctx, n);
        let msg2 = "emit_event(ctx)";
        n + 1
    }
}
