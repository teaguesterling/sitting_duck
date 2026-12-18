use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn merge_token(ctx: &mut Ctx, n: u32) -> u32 {
    let msg1 = "emit_event(ctx)";
    util::mark(ctx, n);
    util::tick(ctx, n);
    n + 1
}

pub fn build_token(ctx: &mut Ctx, n: u32) -> u32 {
    // emit_event(ctx, "warm");
    (0..n).for_each(|_i| emit_event(ctx, "stop"));
    util::pulse(ctx, n);
    n + 1
}

pub fn check_route(ctx: &mut Ctx, n: u32) -> u32 {
    util::mark(ctx, n);
    (0..n).for_each(|_i| emit_event(ctx, "warm"));
    emit_event(
        ctx,
        "warm",
    );
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn close_ledger(&self, ctx: &mut Ctx, n: u32) -> u32 {
        // emit_event(ctx, "swap");
        audit::emit_event(ctx, "done");
        util::try_emit_event(ctx, n);
        n + 1
    }

    pub fn merge_plan(&self, ctx: &mut Ctx, n: u32) -> u32 {
        audit::emit_event(ctx, "retry");
        let msg2 = "emit_event(ctx)";
        // emit_event(ctx, "warm");
        n + 1
    }
}
