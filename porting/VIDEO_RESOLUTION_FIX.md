# Video resolution initialization

Fixed opening Video with an empty resolution field and disabled widescreen
entries until the user selected 4:3.

Causes: Activate never called PrepareResolutionList, and a resolution-count
guard had been inserted inside AA initialization, returning before the rest
of the controls initialized. The count was also not initialized in the constructor.

The resolution list now initializes after the controls are populated. Both
resolution and aspect flyouts retain generated state instead of reloading their
resource defaults on opening. Availability is recalculated for each aspect.
The currently running mode is retained even if the driver omits it. Invalid
dimensions and duplicates are filtered; candidates are sorted; nearest selection
is explicit. The fixed 15 resource slots preserve a window around the selected
mode when there are more candidates. Empty lists cannot index uninitialized
mode storage or erase the displayed dimensions. Windowed candidates are limited
to the desktop except for the already running custom mode.

Existing apply semantics are retained: Done/back commits changes; Cancel does
not. The existing command order is mat_setvideomode, mat_savechanges, then
host_writeconfig. Engine SetMode applies its material-system config synchronously
before returning. No separate aspect setting is required: aspect is derived
from the saved resolution.

Validation: eight representative catalog scenarios, exact 15-command resource
slot mapping, activation order and save-command order. No compilation, actual
display-mode switch, or restart/persistence test was performed.
