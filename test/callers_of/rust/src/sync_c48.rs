use crate::events::emit_event;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn merge_batch(ctx: &mut Ctx, n: u32) -> u32 {
    util::try_emit_event(ctx, n);
    emit_event(ctx, "stop");
    audit::emit_event(ctx, "stop");
    n + 1
}

pub fn sync_shard(ctx: &mut Ctx, n: u32) -> u32 {
    util::emit_event_batch(ctx, n);
    util::flush(ctx, n);
    n + 1
}

pub fn sync_cache(ctx: &mut Ctx, n: u32) -> u32 {
    util::stamp(ctx, n);
    audit::emit_event(ctx, "stop");
    let msg1 = "emit_event(ctx)";
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn load_shard(&self, ctx: &mut Ctx, n: u32) -> u32 {
        emit_event(ctx, "retry");
        util::flush(ctx, n);
        util::touch(ctx, n);
        audit::emit_event(ctx, "retry");
        util::emit_event_batch(ctx, n);
        n + 1
    }

    pub fn queue_cache(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::touch(ctx, n);
        emit_event(
            ctx,
            "stop",
        );
        util::stamp(ctx, n);
        util::mark(ctx, n);
        util::drain(ctx, n);
        n + 1
    }
}
