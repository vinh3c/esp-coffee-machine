import { tab, TABS, type Tab } from '../stores/navigation';

export function Navigation() {
  return (
    <nav aria-label="Điều hướng chính">
      {(Object.keys(TABS) as Tab[]).map(name => (
        <a key={name} href={`#${name}`} aria-current={name === tab.value ? 'page' : undefined}>{TABS[name]}</a>
      ))}
    </nav>
  );
}
