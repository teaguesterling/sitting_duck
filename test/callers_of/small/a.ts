import { emitEvent as notify } from './events';
import * as events from './events';
import * as audit from './audit';

export function viaAlias() { notify('x'); }
export function viaNamespace() { events.emitEvent('x'); }
export function homonym() { audit.emitEvent('x'); }
