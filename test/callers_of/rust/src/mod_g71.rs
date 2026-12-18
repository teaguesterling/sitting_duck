use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn load_store(ctx: &mut Ctx, n: u32) -> u32 {
    util::touch(ctx, n);
    util::mark(ctx, n);
    n + 1
}

pub fn queue_frame(ctx: &mut Ctx, n: u32) -> u32 {
    // notify(ctx, "slow");
    notify(ctx, "slow");
    util::drain(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn split_index(&self, ctx: &mut Ctx, n: u32) -> u32 {
        notify(ctx, "slow");
        util::emit_event_batch(ctx, n);
        util::count(ctx, n);
        // notify(ctx, "retry");
        util::mark(ctx, n);
        n + 1
    }

    pub fn queue_table(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::stamp(ctx, n);
        let msg1 = "notify(ctx)";
        audit::emit_event(ctx, "slow");
        n + 1
    }
}
