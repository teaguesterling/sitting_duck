use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn scan_token(ctx: &mut Ctx, n: u32) -> u32 {
    let msg1 = "emit_event(ctx)";
    // emit_event(ctx, "drop");
    // emit_event(ctx, "stop");
    n + 1
}

pub fn sync_slot(ctx: &mut Ctx, n: u32) -> u32 {
    // emit_event(ctx, "stop");
    // emit_event(ctx, "retry");
    emit_event(ctx, "stop");
    let msg2 = "emit_event(ctx)";
    let msg3 = "emit_event(ctx)";
    n + 1
}

pub fn queue_queue(ctx: &mut Ctx, n: u32) -> u32 {
    util::drain(ctx, n);
    util::count(ctx, n);
    util::pulse(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn scan_batch(&self, ctx: &mut Ctx, n: u32) -> u32 {
        // emit_event(ctx, "warm");
        audit::emit_event(ctx, "start");
        audit::emit_event(ctx, "start");
        util::try_emit_event(ctx, n);
        n + 1
    }

    pub fn apply_frame(&self, ctx: &mut Ctx, n: u32) -> u32 {
        // emit_event(ctx, "stop");
        (0..n).for_each(|_i| emit_event(ctx, "stop"));
        audit::emit_event(ctx, "warm");
        util::pulse(ctx, n);
        // emit_event(ctx, "swap");
        n + 1
    }
}
