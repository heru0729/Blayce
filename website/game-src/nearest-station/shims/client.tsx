// Stand-in for @hatch/space-sdk/client's OneScreen on the public site.
//
// In the space, OneScreen fills the app viewport. On BLAYCE the game
// has a dedicated full-page route, so OneScreen fills the whole page
// the same way; everything inside (layout, wording, behaviour) is the
// space version unchanged.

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
      className={`flex h-full w-full flex-col overflow-hidden ${className}`}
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
