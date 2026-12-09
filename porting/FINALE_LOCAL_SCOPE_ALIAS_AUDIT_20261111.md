# Finale local-script alias lifetime

The c6m3 log in attachment `26d2b194-4b13-4e7e-8a3f-57d3b824aaed`
contains repeated `GasCanPoured` lookup errors from map I/O on `@director`.
This change addresses a demonstrable scope-lifetime defect; gameplay confirmation
of that log symptom remains pending.

## Evidence

- `CDirector::EndLocalScript` exposes its finale-local scope both under the
  finale owner and as `m_hMapScript.LocalScript` for the public map hierarchy.
- `vsquirrel/init.nut` releases the owning slot and clears the scope's delegate
  when its scope reference count reaches zero. An additional map alias does not
  increase that scope reference count and survives the release.
- `VSquirrel_OnCreateScope` tests `name in outer`, which follows delegates.
  Clearing only the finale's own slot therefore leaves an inherited map alias
  that can be reused with a null delegate. Finale functions become unreachable.
- The local `SQVM::DeleteSlot` removes a table's own slot, so clearing the finale
  slot alone does not remove the separate map slot.
- Native cleanup `FUN_0087de70` in
  `C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp`
  releases its previous local scope, checks/removes the parent's `LocalScript`
  slot and creates the new local scope. The additional alias in this port needs
  cleanup as well. This is an adaptation to the port's hierarchy, not a claim
  that its C++ ownership layout matches the original binary.

Delegated lookup semantics were checked against the
[official Squirrel reference](https://squirrel-lang.org/squirreldoc/reference/language/builtin_functions.html):
`in` follows delegation whereas `rawin` inspects only the table itself.

## Change

Before creating a replacement local scope, clear `m_hMapScript.LocalScript`
when the chosen owner is the finale, then clear the owner's slot as before.
Existing publication of the new scope remains intact. No map name, function
name, substitute callback or modified vanilla script is introduced.

## Authorized verification

A table/delegate lifecycle model reproduces the old loss of an inherited
finale callback. With both aliases removed it preserves finale and map lookup
through six consecutive stage replacements. A separate ordinary-map case
retains its original cleanup behavior. Source checks confirm cleanup precedes
creation and adds no map-specific branch. Native cleanup and the actual local
Squirrel create/release/delete implementations were inspected.

No compilation, VM execution or game launch. A model is not a runtime test;
the c6m3 fuel counter and custom finale scripts still require in-game validation.
