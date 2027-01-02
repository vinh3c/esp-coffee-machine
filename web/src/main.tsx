import { render } from 'preact';
import { App } from './App';
import { addStartupImages } from './lib/startupImage';
import { startNavigation } from './stores/navigation';
import { startPageUpdates } from './stores/pageUpdate';
import { startPolling } from './stores/polling';
import './style.css';

startNavigation();
startPageUpdates();

// The page already holds the first view as plain HTML. Draw over it from scratch:
// the address may ask for another tab.
const root = document.getElementById('app')!;
root.textContent = '';
render(<App />, root);

addStartupImages();
startPolling();
