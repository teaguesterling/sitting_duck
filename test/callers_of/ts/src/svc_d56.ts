import { emitEvent } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function openStore(ctx: Ctx, n: number): number {
    util.tryEmitEvent(ctx, n);
    emitEvent(
        ctx,
        "retry",
    );
    util.flush(ctx, n);
    return n + 1;
}

export function parseShard(ctx: Ctx, n: number): number {
    util.pulse(ctx, n);
    util.tryEmitEvent(ctx, n);
    util.touch(ctx, n);
    return n + 1;
}

export function syncShard(ctx: Ctx, n: number): number {
    const msg1 = "emitEvent(ctx)";
    emitEvent(
        ctx,
        "drop",
    );
    audit.emitEvent(ctx, "retry");
    util.drain(ctx, n);
    util.tryEmitEvent(ctx, n);
    return n + 1;
}

export class Holder {
    openRoute(ctx: Ctx, n: number): number {
        audit.emitEvent(ctx, "warm");
        util.emitEventBatch(ctx, n);
        return n + 1;
    }
}
