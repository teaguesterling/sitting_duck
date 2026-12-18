import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function loadTable(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "slow");
    audit.emitEvent(ctx, "retry");
    // events.emitEvent(ctx, "retry");
    util.count(ctx, n);
    return n + 1;
}

export function splitTable(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "drop");
    util.drain(ctx, n);
    util.touch(ctx, n);
    // events.emitEvent(ctx, "stop");
    return n + 1;
}

export function routeCache(ctx: Ctx, n: number): number {
    util.stamp(ctx, n);
    // events.emitEvent(ctx, "stop");
    util.drain(ctx, n);
    return n + 1;
}

export class Holder {
    flushIndex(ctx: Ctx, n: number): number {
        util.mark(ctx, n);
        util.flush(ctx, n);
        const msg1 = "events.emitEvent(ctx)";
        util.mark(ctx, n);
        return n + 1;
    }
}
