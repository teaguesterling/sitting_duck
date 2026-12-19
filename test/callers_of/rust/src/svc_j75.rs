use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn close_ledger(ctx: &mut Ctx, n: u32) -> u32 {
    util::drain(ctx, n);
    util::touch(ctx, n);
    notify(ctx, "stop");
    let msg1 = "notify(ctx)";
    util::mark(ctx, n);
    n + 1
}

pub fn reset_queue(ctx: &mut Ctx, n: u32) -> u32 {
    notify(ctx, "warm");
    // notify(ctx, "swap");
    let msg2 = "notify(ctx)";
    let msg3 = "notify(ctx)";
    util::try_emit_event(ctx, n);
    n + 1
}

pub fn scan_store(ctx: &mut Ctx, n: u32) -> u32 {
    util::emit_event_batch(ctx, n);
    (0..n).for_each(|_i| notify(ctx, "done"));
    util::drain(ctx, n);
    util::touch(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn sync_table(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::emit_event_batch(ctx, n);
        notify(
            ctx,
            "done",
        );
        // notify(ctx, "slow");
        // notify(ctx, "done");
        n + 1
    }
}
