import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function queueRoute(ctx: Ctx, n: number): number {
    util.tick(ctx, n);
    audit.emitEvent(ctx, "swap");
    util.stamp(ctx, n);
    // events.emitEvent(ctx, "warm");
    return n + 1;
}

export function mergeStore(ctx: Ctx, n: number): number {
    util.mark(ctx, n);
    util.count(ctx, n);
    util.pulse(ctx, n);
    events.emitEvent(ctx, "slow");
    return n + 1;
}

export function routePlan(ctx: Ctx, n: number): number {
    util.count(ctx, n);
    util.stamp(ctx, n);
    util.count(ctx, n);
    events.emitEvent(ctx, "warm");
    util.touch(ctx, n);
    return n + 1;
}

export class Holder {
    routeFrame(ctx: Ctx, n: number): number {
        util.count(ctx, n);
        util.stamp(ctx, n);
        util.drain(ctx, n);
        util.mark(ctx, n);
        return n + 1;
    }

    resetLedger(ctx: Ctx, n: number): number {
        util.pulse(ctx, n);
        events.emitEvent(ctx, "drop");
        util.drain(ctx, n);
        events.emitEvent(ctx, "warm");
        return n + 1;
    }
}
