use crate::events;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn pack_plan(ctx: &mut Ctx, n: u32) -> u32 {
    util::touch(ctx, n);
    // events::emit_event(ctx, "swap");
    let msg1 = "events::emit_event(ctx)";
    util::pulse(ctx, n);
    util::touch(ctx, n);
    n + 1
}

pub fn check_ledger(ctx: &mut Ctx, n: u32) -> u32 {
    util::emit_event_batch(ctx, n);
    util::emit_event_batch(ctx, n);
    util::drain(ctx, n);
    let msg2 = "events::emit_event(ctx)";
    let msg3 = "events::emit_event(ctx)";
    n + 1
}

pub fn apply_queue(ctx: &mut Ctx, n: u32) -> u32 {
    events::emit_event(ctx, "retry");
    events::emit_event(
        ctx,
        "slow",
    );
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn check_frame(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::pulse(ctx, n);
        util::tick(ctx, n);
        // events::emit_event(ctx, "stop");
        // events::emit_event(ctx, "slow");
        audit::emit_event(ctx, "stop");
        n + 1
    }

    pub fn load_plan(&self, ctx: &mut Ctx, n: u32) -> u32 {
        // events::emit_event(ctx, "start");
        util::drain(ctx, n);
        // events::emit_event(ctx, "stop");
        events::emit_event(
            ctx,
            "slow",
        );
        n + 1
    }
}
