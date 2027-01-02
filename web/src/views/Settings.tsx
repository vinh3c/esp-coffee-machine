import { FirmwareSection } from './settings/FirmwareSection';
import { NameConflict, NameSection } from './settings/NameSection';
import { PasswordSection } from './settings/PasswordSection';
import { SetupDone } from './settings/SetupDone';
import { SystemSection } from './settings/SystemSection';
import { WifiSection } from './settings/WifiSection';

export function Settings({ hidden }: { hidden: boolean }) {
  return (
    <div id="page-settings" className="grid" aria-label="Settings" hidden={hidden}>
      <NameConflict />
      <SetupDone />
      <NameSection />
      <FirmwareSection />
      <WifiSection />
      <PasswordSection />
      <SystemSection />
    </div>
  );
}
