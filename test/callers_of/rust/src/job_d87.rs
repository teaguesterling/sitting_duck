use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn queue_plan(ctx: &mut Ctx, n: u32) -> u32 {
    audit::emit_event(ctx, "swap");
    util::drain(ctx, n);
    n + 1
}

pub fn reset_route(ctx: &mut Ctx, n: u32) -> u32 {
    util::stamp(ctx, n);
    audit::emit_event(ctx, "swap");
    // emit_event(ctx, "start");
    n + 1
}

pub fn parse_slot(ctx: &mut Ctx, n: u32) -> u32 {
    util::pulse(ctx, n);
    util::tick(ctx, n);
    util::stamp(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn sync_queue(&self, ctx: &mut Ctx, n: u32) -> u32 {
        // emit_event(ctx, "slow");
        util::touch(ctx, n);
        util::count(ctx, n);
        n + 1
    }
}
