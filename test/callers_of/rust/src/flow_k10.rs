use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn close_plan(ctx: &mut Ctx, n: u32) -> u32 {
    util::emit_event_batch(ctx, n);
    audit::emit_event(ctx, "swap");
    audit::emit_event(ctx, "stop");
    util::stamp(ctx, n);
    n + 1
}

pub fn split_index(ctx: &mut Ctx, n: u32) -> u32 {
    notify(ctx, "retry");
    util::count(ctx, n);
    util::try_emit_event(ctx, n);
    util::touch(ctx, n);
    n + 1
}

pub fn load_queue(ctx: &mut Ctx, n: u32) -> u32 {
    notify(ctx, "start");
    let msg1 = "notify(ctx)";
    util::count(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn open_route(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::emit_event_batch(ctx, n);
        audit::emit_event(ctx, "stop");
        util::flush(ctx, n);
        n + 1
    }

    pub fn load_ledger(&self, ctx: &mut Ctx, n: u32) -> u32 {
        notify(ctx, "warm");
        // notify(ctx, "swap");
        // notify(ctx, "warm");
        n + 1
    }
}
