import preact from '@preact/preset-vite';
import { defineConfig } from 'vite';

// `npm run dev` shows this code with a real board behind it, without flashing.
// Commands reach that board too: a valve or heater test really runs.
const board = process.env.BOARD ?? 'http://coffee.local';

export default defineConfig({
  plugins: [preact()],
  server: { proxy: { '/api': { target: board, changeOrigin: true } } },
});
