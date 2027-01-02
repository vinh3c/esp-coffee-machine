/** The open tab. It lives in the address, so a reload and the back gesture keep it. */
import { signal } from '@preact/signals';

export const TABS = { dashboard: 'Dashboard', settings: 'Settings', tests: 'Function Tests' };
export type Tab = keyof typeof TABS;

export const tab = signal<Tab>('dashboard');

const inAddress = () => location.hash.slice(1);

/** Whether the address asks for a certain tab. */
export const hasTab = () => inAddress() in TABS;

export function openTab(name: Tab) {
  location.hash = name;
}

function readAddress() {
  tab.value = hasTab() ? (inAddress() as Tab) : 'dashboard';
}

export function startNavigation() {
  readAddress();
  window.addEventListener('hashchange', () => {
    readAddress();
    // Tabs are only clickable while in view, and then nothing scrolls. After a
    // back gesture from far down a page, return to the tab bar.
    const bar = document.querySelector('nav')!;
    if (scrollY > bar.offsetTop + bar.offsetHeight) scrollTo(0, bar.offsetTop);
  });
}
