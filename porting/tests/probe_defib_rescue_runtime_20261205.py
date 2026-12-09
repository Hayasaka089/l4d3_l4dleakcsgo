"""Isolated authored closet and defib recovery probe; not a visual-render test."""
import json
import re
import time
from pathlib import Path
import probe_terror_gameplay as harness

original_send = harness.PersistentConsole.send


def send_with_probe(self, command):
    original_send(self, command)
    if not command.startswith('script printl("PARITY_MODE '):
        return

    def send(cmd):
        original_send(self, cmd)

    def sample(cmd, marker, attempts=10, required=True):
        offset = harness.LOG.stat().st_size if harness.LOG.exists() else 0
        for _ in range(attempts):
            send(cmd)
            time.sleep(1)
            lines = [x for x in harness.read_since(offset).splitlines() if x.startswith(marker)]
            if lines:
                return lines[-1]
        if required:
            tail = harness.read_since(offset)[-1800:]
            raise RuntimeError('No runtime sample: ' + marker + '\nRecent console:\n' + tail)
        return None

    # The director's script can initialize before the listen client finishes
    # loading its models and actually joins the survivor team.
    sample('script if (GetListenServerHost()!=null && GetListenServerHost().GetTeam()==2) printl("DR_HOST_READY")', 'DR_HOST_READY', 65)
    send('sv_cheats 1')
    send('script_execute defib_rescue_runtime_probe_20261205')
    sample('script if ("DRFindBot" in getroottable()) printl("DR_SCRIPT_READY")', 'DR_SCRIPT_READY')
    # Wait for normal population first. If the isolated listen server has no
    # survivor bot, use the existing NextBot command, not a synthetic entity.
    if not sample('script DRFindBot()', 'DR_BOT_READY', 20, required=False):
        send('status')
        send('sb_add')
        sample('script DRFindBot()', 'DR_BOT_READY', 25)
    send('director_stop; sb_dont_shoot 1; rescue_min_dead_time 0; rescue_distance 0; rescue_spawn_range 20000; rescue_spawn_flow 20000; rescue_range 20000; rescue_ignore_distance 20000; rescue_interval 0.5; cl_firstperson_actions 1')
    before = sample('script DRViewmodels("before")', 'DR_VIEWMODELS before ')
    send('script drVictim.TakeDamage(10000,0,drHost)')
    time.sleep(1)
    send('script if(!drVictim.IsDead()) drVictim.TakeDamage(10000,0,drHost)')
    sample('script if(drVictim.IsDead()) printl("DR_BOT_DEAD")', 'DR_BOT_DEAD')
    # Locate a real waiting actor, not a synthetic rescue entity or forced Rescue input.
    sample('script DRFindSpot()', 'DR_ASSIGNED', 25)
    send('script ::drDoor <- NetProps.GetPropEntity(drSpot,"DataMap.m_hRescueDoor")')
    sample('script if(drDoor!=null) printl("DR_DOOR "+drDoor.entindex())', 'DR_DOOR')
    send('script EntFireByHandle(drDoor,"Open","",0,drHost,drHost)')
    rescued = sample('script if(!drVictim.IsDead()) printl("DR_RESCUED health="+drVictim.GetHealth()+" assigned="+(NetProps.GetPropEntity(drSpot,"m_survivor")!=null))', 'DR_RESCUED', 10)
    if not re.fullmatch(r'DR_RESCUED health=50 assigned=false\s*', rescued):
        raise RuntimeError('Rescue failed health/ownership postcondition: ' + rescued)
    # Exercise the real defib resurrection entry point on the local player.
    # This is not a claim that the item animation or rendered arms were tested.
    send('script drHost.TakeDamage(10000,0,drVictim)')
    time.sleep(1)
    send('script if(!drHost.IsDead()) drHost.TakeDamage(10000,0,drVictim)')
    sample('script if(drHost.IsDead()) printl("DR_HOST_DEAD")', 'DR_HOST_DEAD')
    send('script drHost.ReviveByDefib()')
    sample('script if(!drHost.IsDead()) printl("DR_DEFIB_ALIVE health="+drHost.GetHealth())', 'DR_DEFIB_ALIVE', 10)
    time.sleep(8)
    after = sample('script DRViewmodels("after")', 'DR_VIEWMODELS after ')
    validate_viewmodels(before, after)


def validate_viewmodels(before, after):
    def decode(line):
        return {key: int(value) for key, value in re.findall(r'(\w+)=(-?\d+)', line)}

    b, a = decode(before), decode(after)
    nodraw = 0x20
    for label, vm in [('before', b), ('after', a)]:
        if vm.get('vm', 0) <= 0 or vm.get('effects', -1) & nodraw or vm.get('observer') != 0:
            raise RuntimeError('Invalid weapon viewmodel ' + label + ': ' + str(vm))
    # Some weapons contain their hands in the weapon model. Only require a
    # separate visible addon if the original active weapon had one.
    if b.get('arms', 0) > 0 and not b.get('armEffects', -1) & nodraw:
        if a.get('arms', 0) <= 0 or a.get('armEffects', -1) & nodraw:
            raise RuntimeError('Visible arms addon did not recover: ' + str(a))


if __name__ == '__main__':
    harness.args = harness.parser.parse_args()
    if not harness.args.isolated_concurrent or not harness.args.persistent_console:
        raise SystemExit('Use an isolated runtime and persistent console')
    harness.GAME = harness.args.game_root.resolve()
    assert (harness.ROOT / 'porting').resolve() in harness.GAME.parents
    script = harness.GAME / 'left4dead3/scripts/vscripts/defib_rescue_runtime_probe_20261205.nut'
    assert harness.GAME in script.resolve().parents
    script.parent.mkdir(parents=True, exist_ok=True)
    script.write_text('''
::drHost <- GetListenServerHost();
::drVictim <- null;
::drSpot <- null;
::DRFindBot <- function() {
    for (local p=null; (p=Entities.FindByClassname(p,"player"))!=null;) {
        if (p!=drHost && p.GetTeam()==2 && IsPlayerABot(p) && !p.IsDead()) {
            drVictim=p; printl("DR_BOT_READY "+p.GetHealth()); return;
        }
    }
}
::DRFindSpot <- function() {
    for (local e=null; (e=Entities.FindByClassname(e,"info_survivor_rescue"))!=null;) {
        if(NetProps.GetPropEntity(e,"m_survivor")==drVictim) {
            drSpot=e; printl("DR_ASSIGNED "+e.entindex()); return;
        }
    }
}
::DRViewmodels <- function(stage) {
    local vm=NetProps.GetPropEntityArray(drHost,"m_hViewModel",0);
    local arms=NetProps.GetPropEntityArray(drHost,"m_hViewModel",1);
    if(vm!=null) printl("DR_VIEWMODELS "+stage+" vm="+NetProps.GetPropInt(vm,"m_nModelIndex")+" arms="+(arms!=null?NetProps.GetPropInt(arms,"m_nModelIndex"):0)+" effects="+NetProps.GetPropInt(vm,"m_fEffects")+" armEffects="+(arms!=null?NetProps.GetPropInt(arms,"m_fEffects"):32)+" observer="+NetProps.GetPropInt(drHost,"m_iObserverMode"));
}
''', encoding='ascii')
    harness.PersistentConsole.send = send_with_probe
    result = harness.probe('coop')
    data = (harness.OUT / f'parity_{harness.args.label}_coop.log').read_text(encoding='utf-8')
    result['observations'] = [x for x in data.splitlines() if x.startswith('DR_')]
    required = ('DR_HOST_READY', 'DR_SCRIPT_READY', 'DR_BOT_READY', 'DR_BOT_DEAD',
                'DR_ASSIGNED', 'DR_DOOR', 'DR_RESCUED', 'DR_HOST_DEAD',
                'DR_DEFIB_ALIVE', 'DR_VIEWMODELS before ', 'DR_VIEWMODELS after ')
    result['missing_observations'] = [m for m in required if not any(x.startswith(m) for x in result['observations'])]
    print(json.dumps(result, indent=2))
    raise SystemExit(1 if result.get('error') or not result['vm_query'] or result['missing_observations'] else 0)
