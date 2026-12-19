use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn flush_slot(ctx: &mut Ctx, n: u32) -> u32 {
    util::flush(ctx, n);
    // emit_event(ctx, "warm");
    util::stamp(ctx, n);
    emit_event(ctx, "stop");
    util::touch(ctx, n);
    n + 1
}

pub fn split_cache(ctx: &mut Ctx, n: u32) -> u32 {
    let msg1 = "emit_event(ctx)";
    util::mark(ctx, n);
    audit::emit_event(ctx, "swap");
    n + 1
}

pub fn queue_cache(ctx: &mut Ctx, n: u32) -> u32 {
    audit::emit_event(ctx, "slow");
    util::mark(ctx, n);
    let msg2 = "emit_event(ctx)";
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn close_entry(&self, ctx: &mut Ctx, n: u32) -> u32 {
        let msg3 = "emit_event(ctx)";
        emit_event(
            ctx,
            "swap",
        );
        emit_event(
            ctx,
            "stop",
        );
        n + 1
    }
}
