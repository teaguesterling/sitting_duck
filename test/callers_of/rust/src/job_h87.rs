use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn build_table(ctx: &mut Ctx, n: u32) -> u32 {
    util::try_emit_event(ctx, n);
    util::drain(ctx, n);
    audit::emit_event(ctx, "stop");
    util::stamp(ctx, n);
    n + 1
}

pub fn sync_frame(ctx: &mut Ctx, n: u32) -> u32 {
    util::count(ctx, n);
    audit::emit_event(ctx, "slow");
    // emit_event(ctx, "retry");
    util::touch(ctx, n);
    audit::emit_event(ctx, "done");
    n + 1
}

pub fn route_store(ctx: &mut Ctx, n: u32) -> u32 {
    util::flush(ctx, n);
    audit::emit_event(ctx, "warm");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn apply_route(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::tick(ctx, n);
        // emit_event(ctx, "slow");
        emit_event(
            ctx,
            "start",
        );
        util::touch(ctx, n);
        n + 1
    }
}
