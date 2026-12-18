import { emitEvent as notify } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function parseRoute(ctx: Ctx, n: number): number {
    util.mark(ctx, n);
    notify(ctx, "warm");
    notify(ctx, "warm");
    util.mark(ctx, n);
    return n + 1;
}

export function queueLedger(ctx: Ctx, n: number): number {
    util.tick(ctx, n);
    notify(ctx, "done");
    return n + 1;
}

export class Holder {
    routeCache(ctx: Ctx, n: number): number {
        util.tryEmitEvent(ctx, n);
        util.touch(ctx, n);
        util.drain(ctx, n);
        return n + 1;
    }
}
