import type { Ref } from 'preact';

interface Props {
  id: string;
  label: string;
  value: string;
  onChange: (value: string) => void;
  maxLength: number;
  type?: 'text' | 'password';
  required?: boolean;
  help?: string;
  inputRef?: Ref<HTMLInputElement>;
}

/** Names and passwords: the phone must not correct or capitalize them. */
export function TextField({ id, label, value, onChange, maxLength, type = 'text', required, help, inputRef }: Props) {
  return (
    <>
      <label for={id}>{label}</label>
      <input
        id={id}
        ref={inputRef}
        type={type as 'text'} // Preact's types want one fixed type per element.
        maxLength={maxLength}
        required={required}
        value={value}
        onInput={event => onChange(event.currentTarget.value)}
        autocomplete="off"
        autocapitalize="none"
        autocorrect="off"
        spellcheck={false}
        aria-describedby={help ? `${id}-help` : undefined}
      />
      {help && <p id={`${id}-help`} className="muted">{help}</p>}
    </>
  );
}
