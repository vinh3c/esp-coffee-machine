import { Banners } from './components/Banners';
import { Header } from './components/Header';
import { Navigation } from './components/Navigation';
import { Splash } from './components/Splash';
import { tab } from './stores/navigation';
import { Dashboard } from './views/Dashboard';
import { FunctionTests } from './views/FunctionTests';
import { Settings } from './views/Settings';

/** Every view stays in the page while hidden, so half-filled forms survive a tab change. */
export function App() {
  return (
    <>
      <Splash />
      <Header />
      <Navigation />
      <Banners />
      <Dashboard hidden={tab.value !== 'dashboard'} />
      <Settings hidden={tab.value !== 'settings'} />
      <FunctionTests hidden={tab.value !== 'tests'} />
    </>
  );
}
