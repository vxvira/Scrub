// Playwright runs the Electron app against the mock sidecar (dev/mock-sidecar.mjs). One worker and one Electron
// instance for the whole run: every spec shares the window and starts from a clean editor area (see test/e2e/fixtures.ts).
// Never run in CI by default (`npm run test:e2e` after `npm run build`).

import { defineConfig } from '@playwright/test';

export default defineConfig({
  testDir: 'test/e2e',
  testMatch: '*.spec.ts',
  workers: 1,
  fullyParallel: false,
  retries: 0,
  timeout: 60_000,
  expect: { timeout: 10_000 },
  reporter: [['list']],
  outputDir: 'test-results',
});
