// Stand-in for @hatch/space-sdk/client's OneScreen on the public site.
//
// In the space, OneScreen fills the app viewport. Embedded in a BLAYCE
// page, the game gets a tall framed area instead; everything inside
// (layout, wording, behaviour) is the space version unchanged.

import type { ReactNode } from "react";

export function OneScreen({
  className = "",
  children,
}: {
  className?: string;
  children: ReactNode;
}) {
  return (
    <div
      className={`flex flex-col overflow-hidden rounded-3xl ring-1 ring-black/10 ${className}`}
      style={{ height: "min(88svh, 920px)", minHeight: 560 }}
    >
      {children}
    </div>
  );
}

OneScreen.Fill = function Fill({
  scroll = false,
  children,
}: {
  scroll?: boolean;
  children: ReactNode;
}) {
  return (
    <div
      className="min-h-0 flex-1"
      style={scroll ? { overflowY: "auto" } : undefined}
    >
      {children}
    </div>
  );
};
