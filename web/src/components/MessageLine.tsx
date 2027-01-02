import type { ComponentChildren } from 'preact';

export interface Message {
  text: ComponentChildren;
  bad?: boolean;
}

interface Props {
  id: string;
  message: Message | null;
  className?: string;
}

/** The outcome of an action. Always in the page, so that screen readers announce changes. */
export function MessageLine({ id, message, className = '' }: Props) {
  return (
    <p id={id} role="status" hidden={!message} className={`${className} ${message?.bad ? 'bad' : ''}`}>
      {message?.text}
    </p>
  );
}
