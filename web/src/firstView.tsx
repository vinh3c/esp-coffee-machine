import { renderToString } from 'preact-render-to-string';
import { App } from './App';

/** Used only by build.ts. */
export const firstView = () => renderToString(<App />);
