use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn load_table(ctx: &mut Ctx, n: u32) -> u32 {
    util::tick(ctx, n);
    util::drain(ctx, n);
    audit::emit_event(ctx, "warm");
    util::touch(ctx, n);
    util::mark(ctx, n);
    n + 1
}

pub fn route_table(ctx: &mut Ctx, n: u32) -> u32 {
    audit::emit_event(ctx, "drop");
    util::try_emit_event(ctx, n);
    // emit_event(ctx, "slow");
    n + 1
}

pub fn check_token(ctx: &mut Ctx, n: u32) -> u32 {
    (0..n).for_each(|_i| emit_event(ctx, "start"));
    util::count(ctx, n);
    emit_event(ctx, "warm");
    emit_event(ctx, "start");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn parse_route(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::try_emit_event(ctx, n);
        util::mark(ctx, n);
        n + 1
    }
}
