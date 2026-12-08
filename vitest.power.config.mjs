import {cloudflareTest} from '@cloudflare/vitest-plugin';
import {defineConfig} from 'vitest/config';
export default defineConfig({
  plugins:[cloudflareTest({main:'./worker/auto-power.mjs',miniflare:{
    compatibilityDate:'2026-12-07',compatibilityFlags:['nodejs_compat'],
    bindings:{AUTO_POWER_ENCRYPTION_KEY:'1'.repeat(64)},
    durableObjects:{AUTO_POWER:{className:'AutoPowerCoordinator',useSQLite:true}}
  }})],test:{include:['tests/auto-power.runtime.test.mjs']}
});
