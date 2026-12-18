use crate::events;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn load_table(ctx: &mut Ctx, n: u32) -> u32 {
    util::count(ctx, n);
    let msg1 = "events::emit_event(ctx)";
    util::try_emit_event(ctx, n);
    n + 1
}

pub fn pack_batch(ctx: &mut Ctx, n: u32) -> u32 {
    util::count(ctx, n);
    util::count(ctx, n);
    // events::emit_event(ctx, "retry");
    let msg2 = "events::emit_event(ctx)";
    n + 1
}

pub fn close_batch(ctx: &mut Ctx, n: u32) -> u32 {
    util::count(ctx, n);
    util::mark(ctx, n);
    util::count(ctx, n);
    util::pulse(ctx, n);
    util::try_emit_event(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn open_plan(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::mark(ctx, n);
        let msg3 = "events::emit_event(ctx)";
        util::drain(ctx, n);
        util::stamp(ctx, n);
        n + 1
    }

    pub fn check_index(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::count(ctx, n);
        util::count(ctx, n);
        util::pulse(ctx, n);
        util::tick(ctx, n);
        // events::emit_event(ctx, "stop");
        n + 1
    }
}
