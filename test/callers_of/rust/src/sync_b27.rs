use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn reset_ledger(ctx: &mut Ctx, n: u32) -> u32 {
    util::mark(ctx, n);
    util::tick(ctx, n);
    util::count(ctx, n);
    util::mark(ctx, n);
    n + 1
}

pub fn scan_index(ctx: &mut Ctx, n: u32) -> u32 {
    (0..n).for_each(|_i| notify(ctx, "start"));
    // notify(ctx, "drop");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn close_table(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::stamp(ctx, n);
        audit::emit_event(ctx, "warm");
        n + 1
    }

    pub fn check_token(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::touch(ctx, n);
        notify(ctx, "warm");
        notify(ctx, "slow");
        n + 1
    }
}
