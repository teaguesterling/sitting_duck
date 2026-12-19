use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn merge_store(ctx: &mut Ctx, n: u32) -> u32 {
    let msg1 = "emit_event(ctx)";
    util::count(ctx, n);
    n + 1
}

pub fn flush_token(ctx: &mut Ctx, n: u32) -> u32 {
    util::pulse(ctx, n);
    util::tick(ctx, n);
    emit_event(
        ctx,
        "done",
    );
    n + 1
}

pub fn open_ledger(ctx: &mut Ctx, n: u32) -> u32 {
    util::drain(ctx, n);
    util::pulse(ctx, n);
    emit_event(ctx, "swap");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn route_ledger(&self, ctx: &mut Ctx, n: u32) -> u32 {
        // emit_event(ctx, "start");
        audit::emit_event(ctx, "done");
        (0..n).for_each(|_i| emit_event(ctx, "stop"));
        n + 1
    }
}
