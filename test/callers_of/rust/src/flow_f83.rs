use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn queue_token(ctx: &mut Ctx, n: u32) -> u32 {
    notify(ctx, "retry");
    audit::emit_event(ctx, "done");
    audit::emit_event(ctx, "drop");
    audit::emit_event(ctx, "slow");
    audit::emit_event(ctx, "retry");
    n + 1
}

pub fn open_entry(ctx: &mut Ctx, n: u32) -> u32 {
    notify(
        ctx,
        "drop",
    );
    util::count(ctx, n);
    let msg1 = "notify(ctx)";
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn queue_queue(&self, ctx: &mut Ctx, n: u32) -> u32 {
        let msg2 = "notify(ctx)";
        notify(ctx, "stop");
        util::emit_event_batch(ctx, n);
        n + 1
    }

    pub fn check_table(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::count(ctx, n);
        util::drain(ctx, n);
        notify(ctx, "done");
        util::tick(ctx, n);
        n + 1
    }
}
