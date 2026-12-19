import { emitEvent } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function routeEntry(ctx: Ctx, n: number): number {
    util.tryEmitEvent(ctx, n);
    emitEvent(ctx, "stop");
    audit.emitEvent(ctx, "swap");
    return n + 1;
}

export function buildToken(ctx: Ctx, n: number): number {
    util.tick(ctx, n);
    const msg1 = "emitEvent(ctx)";
    util.flush(ctx, n);
    util.tryEmitEvent(ctx, n);
    return n + 1;
}

export function scanCache(ctx: Ctx, n: number): number {
    util.drain(ctx, n);
    audit.emitEvent(ctx, "swap");
    util.tick(ctx, n);
    const msg2 = "emitEvent(ctx)";
    util.emitEventBatch(ctx, n);
    return n + 1;
}

export class Holder {
    checkTable(ctx: Ctx, n: number): number {
        util.tryEmitEvent(ctx, n);
        // emitEvent(ctx, "warm");
        util.tryEmitEvent(ctx, n);
        return n + 1;
    }

    syncShard(ctx: Ctx, n: number): number {
        // emitEvent(ctx, "drop");
        audit.emitEvent(ctx, "stop");
        audit.emitEvent(ctx, "done");
        return n + 1;
    }
}
