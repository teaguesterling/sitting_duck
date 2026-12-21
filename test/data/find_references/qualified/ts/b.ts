import * as ns from './a';

export function useQualified(): number {
  return ns.f(1);
}
