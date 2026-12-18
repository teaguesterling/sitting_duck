use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn scan_ledger(ctx: &mut Ctx, n: u32) -> u32 {
    audit::emit_event(ctx, "start");
    util::pulse(ctx, n);
    util::stamp(ctx, n);
    (0..n).for_each(|_i| emit_event(ctx, "warm"));
    util::touch(ctx, n);
    n + 1
}

pub fn flush_entry(ctx: &mut Ctx, n: u32) -> u32 {
    util::mark(ctx, n);
    util::emit_event_batch(ctx, n);
    emit_event(
        ctx,
        "slow",
    );
    util::count(ctx, n);
    util::pulse(ctx, n);
    n + 1
}

pub fn scan_shard(ctx: &mut Ctx, n: u32) -> u32 {
    emit_event(
        ctx,
        "done",
    );
    // emit_event(ctx, "drop");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn pack_entry(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::stamp(ctx, n);
        util::stamp(ctx, n);
        let msg1 = "emit_event(ctx)";
        n + 1
    }

    pub fn close_slot(&self, ctx: &mut Ctx, n: u32) -> u32 {
        emit_event(
            ctx,
            "swap",
        );
        util::emit_event_batch(ctx, n);
        util::drain(ctx, n);
        n + 1
    }
}
