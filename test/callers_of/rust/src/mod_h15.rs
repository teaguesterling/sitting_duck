use crate::events;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn build_slot(ctx: &mut Ctx, n: u32) -> u32 {
    util::pulse(ctx, n);
    util::flush(ctx, n);
    util::flush(ctx, n);
    n + 1
}

pub fn flush_plan(ctx: &mut Ctx, n: u32) -> u32 {
    audit::emit_event(ctx, "swap");
    let msg1 = "events::emit_event(ctx)";
    util::count(ctx, n);
    n + 1
}

pub fn parse_token(ctx: &mut Ctx, n: u32) -> u32 {
    util::emit_event_batch(ctx, n);
    util::emit_event_batch(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn scan_index(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::flush(ctx, n);
        let msg2 = "events::emit_event(ctx)";
        util::tick(ctx, n);
        let msg3 = "events::emit_event(ctx)";
        n + 1
    }
}
