// Check marks for menu items that toggle a setting (word wrap, minimap ...): command id -> current state.

const checks = new Map<string, () => boolean>();

export function registerMenuCheck(commandId: string, state: () => boolean): void {
  checks.set(commandId, state);
}

/** undefined when the command is not a toggle. */
export function menuChecked(commandId: string): boolean | undefined {
  return checks.get(commandId)?.();
}
