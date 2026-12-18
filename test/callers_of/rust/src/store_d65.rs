use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn check_token(ctx: &mut Ctx, n: u32) -> u32 {
    let msg1 = "notify(ctx)";
    // notify(ctx, "swap");
    n + 1
}

pub fn check_shard(ctx: &mut Ctx, n: u32) -> u32 {
    util::flush(ctx, n);
    // notify(ctx, "stop");
    util::try_emit_event(ctx, n);
    n + 1
}

pub fn open_table(ctx: &mut Ctx, n: u32) -> u32 {
    audit::emit_event(ctx, "slow");
    util::touch(ctx, n);
    util::tick(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn route_token(&self, ctx: &mut Ctx, n: u32) -> u32 {
        // notify(ctx, "drop");
        let msg2 = "notify(ctx)";
        (0..n).for_each(|_i| notify(ctx, "slow"));
        n + 1
    }
}
