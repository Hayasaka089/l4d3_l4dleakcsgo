"""Owned real Survival, Scavenge and Versus results; no replicated state writes.

    python porting/tests/probe_hud_mode_results_runtime.py --guard-only
    python porting/tests/probe_hud_mode_results_runtime.py --modes survival scavenge --resolution 1280 720
    python porting/tests/probe_hud_mode_results_runtime.py --modes survival scavenge --resolution 1920 1080

Survival uses the proven survival_start + real damage/wipe path. Scavenge
accepts auto-start or scavenge_start and real timeout/wipe in BOTH halves.
Versus uses real survivor damage after the native start path. No synthetic
cans, scores or manually opened results. Shortened timer cvars are explicit
diagnostic settings in the owned process. Captures verify state, not visual parity.
"""
import argparse
import hashlib
import json
import math
import re
import secrets
import subprocess
import time

import probe_terror_gameplay as common

NUM = r"[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?"


def probe(root, mode, args):
    from PIL import Image, ImageStat

    common.require_exclusive_game_session(root)
    game = root / "left4dead3"
    mapname = "c1m2_streets" if mode == "versus" else "c1m4_atrium"
    tag = "hud_mode_results_" + mode + "_" + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True)
    log = game / (tag + ".log")
    old_log = common.LOG
    common.LOG = log
    configs = {p: p.read_bytes() if p.exists() else None for p in
               (game / "cfg" / n for n in ("config.cfg", "video.txt", "video.cfg"))}
    password = secrets.token_hex(24)
    (server, client, console), held = common.reserve_ports()
    resolution = tuple(args.resolution)
    command = [str(root / "left4dead3.exe"), "-game", str(game), "-novid", "-windowed", "-noborder",
               "-w", str(resolution[0]), "-h", str(resolution[1]), "-console", "-condebug",
               "-port", str(server), "+clientport", str(client), "-netconport", str(console),
               "-netconpassword", password, "+con_logfile", log.name, "+sv_lan", "1",
               "+mp_gamemode", mode, "+map", mapname]
    report = dict(mode=mode, resolution=resolution, samples=[], captures={}, events=[], cvars={}, errors=[], success=False)
    proc = conn = None
    originals = {}
    host = None

    def offset():
        return log.stat().st_size if log.exists() else 0

    def send(cmd):
        if cmd.startswith("script ") and ";" in cmd:
            raise ValueError("Console splits semicolons in VScript")
        common.require_owned_listener(proc, console)
        conn.send(cmd)

    def expect(pattern, mark, timeout=8):
        until = time.monotonic() + timeout
        while time.monotonic() < until:
            if proc.poll() is not None:
                raise RuntimeError("Owned process exited")
            m = re.search(pattern, common.read_since(mark), re.M)
            if m:
                return m
            time.sleep(.1)
        raise RuntimeError("Missing readback: " + pattern)

    def query(expression, pattern):
        nonce = "HUDRESULT_" + secrets.token_hex(5)
        mark = offset()
        send('script printl("'+nonce+' "+('+expression+'))')
        return expect(r'^'+nonce+' '+pattern+r'\s*$', mark)

    def cvar(name):
        mark = offset()
        send(name)
        return float(expect(r'^\s*"'+re.escape(name)+rf'"\s*=\s*"?({NUM})"?(?=\s|$)', mark)[1])

    def set_cvar(name, value):
        if name not in originals:
            originals[name] = cvar(name)
        send(f"{name} {value:g}")
        applied = cvar(name)
        if not math.isfinite(applied) or abs(applied-value) > .01:
            raise RuntimeError("Cvar not applied: " + name)
        report["cvars"][name] = dict(original=originals[name], applied=applied)

    def sample(label):
        send('script ::hrRules <- Entities.FindByClassname(null,"terror_gamerules")')
        send('script ::hrHost <- GetListenServerHost()')
        send('script ::hrResource <- Entities.FindByClassname(null,"terror_player_manager")')
        a = query('Director.GetMapName()+" "+Director.GetGameMode()+" "+hrHost.GetEntityIndex()+" "+hrHost.GetTeam()+" "+Time()', r'(\S+) (\S+) (\d+) (\d+) ('+NUM+')')
        b = query('+" "+'.join('NetProps.GetPropFloat(hrRules,"'+p+'")' for p in ("m_flRoundStartTime", "m_flRoundEndTime", "m_flTeamBestRoundTime", "m_flScavengeTimeRemaining")), ' '.join('('+NUM+')' for _ in range(4)))
        row = dict(label=label, map=a[1], mode=a[2], host=int(a[3]), team=int(a[4]), time=float(a[5]),
                   start=float(b[1]), end=float(b[2]), best=float(b[3]), remaining=float(b[4]))
        if row["map"] != mapname or row["mode"] != mode or row["team"] not in (2,3) or (host is not None and row["host"] != host):
            raise RuntimeError("Unexpected session identity: " + repr(row))
        if mode == "survival":
            c = query('NetProps.GetPropFloatArray(hrResource,"m_flSurvivalRecordTime",hrHost.GetEntityIndex())', '('+NUM+')')
            row["record"] = float(c[1])
        elif mode == "scavenge":
            c = query('NetProps.GetPropInt(hrRules,"m_nRoundNumber")+" "+NetProps.GetPropBool(hrRules,"m_bInSecondHalfOfRound")+" "+NetProps.GetPropBool(hrRules,"m_bAreTeamsFlipped")', r'(\d+) (true|false) (true|false)')
            row.update(round=int(c[1]), second=c[2]=="true", flipped=c[3]=="true")
            r = row["round"]*2
            d = query('+" "+'.join((f'NetProps.GetPropIntArray(hrRules,"m_iScavengeTeamScore",{r})', f'NetProps.GetPropIntArray(hrRules,"m_iScavengeTeamScore",{r+1})', 'NetProps.GetPropIntArray(hrRules,"m_iScavengeMatchScore",0)', 'NetProps.GetPropIntArray(hrRules,"m_iScavengeMatchScore",1)', 'NetProps.GetPropFloatArray(hrRules,"m_flTeamRoundTime",0)', 'NetProps.GetPropFloatArray(hrRules,"m_flTeamRoundTime",1)')), r'(\d+) (\d+) (\d+) (\d+) ('+NUM+r') ('+NUM+r')')
            row.update(scores=[int(d[1]),int(d[2])], match=[int(d[3]),int(d[4])], team_times=[float(d[5]),float(d[6])])
        else:
            c = query('NetProps.GetPropBool(hrRules,"m_bInSecondHalfOfRound")+" "+NetProps.GetPropIntArray(hrRules,"m_iChapterScore",0)+" "+NetProps.GetPropIntArray(hrRules,"m_iChapterScore",1)+" "+NetProps.GetPropIntArray(hrRules,"m_iCampaignScore",0)+" "+NetProps.GetPropIntArray(hrRules,"m_iCampaignScore",1)', r'(true|false) (\d+) (\d+) (\d+) (\d+)')
            row.update(second=c[1]=="true", chapter=[int(c[2]),int(c[3])], campaign=[int(c[4]),int(c[5])])
        report["samples"].append(row)
        return row

    def wait(label, predicate, timeout):
        until = time.monotonic() + timeout
        while time.monotonic() < until:
            row = sample(label)
            if predicate(row):
                return row
            time.sleep(.3)
        raise RuntimeError("State not reached: " + label)

    def event(name, mark, timeout=8):
        expect(r'^'+tag+' EVENT '+re.escape(name)+r'\s*$', mark, timeout)
        report["events"].append(name)

    def register_end_listener():
        # Only round_end is declared for ordinary Scavenge half/round
        # completion in the retail event catalog. Timer expiry is map I/O.
        # Re-register after a map-script reset, but never duplicate callbacks
        # in the same VM. The root table is cleared with the VM.
        send('script if(!("hrEndEvents" in getroottable())) ::hrEndEvents <- { OnGameEvent_round_end=function(p) { printl("'+tag+' END "+p.reason+" "+p.winner+" "+Time()) } }')
        send('script if(!("hrEndRegistered" in getroottable())) __CollectGameEventCallbacks(hrEndEvents)')
        send('script ::hrEndRegistered <- true')
        query('("hrEndEvents" in getroottable()) && hrEndRegistered',r'true')

    def end_event(mark, reasons, start):
        m=expect(r'^'+tag+r' END ('+'|'.join(map(str,reasons))+r') (\d+) ('+NUM+r')\s*$',mark,12)
        result=dict(name="round_end",reason=int(m[1]),winner=int(m[2]),time=float(m[3]))
        if result["time"] < start:
            raise RuntimeError("Stale round_end event")
        report["events"].append(result)
        return result

    def survivor_roster():
        nonce="RESULTROSTER_"+secrets.token_hex(5)
        mark=offset()
        for first in range(1,33,8):
            send('script foreach(i in ['+','.join(map(str,range(first,first+8)))+']) if(PlayerInstanceFromIndex(i)!=null && PlayerInstanceFromIndex(i).GetTeam()==2) printl("'+nonce+' "+i+" "+PlayerInstanceFromIndex(i).IsDead()+" "+PlayerInstanceFromIndex(i).IsIncapacitated())')
        send('script printl("'+nonce+' DONE")')
        expect(r'^'+nonce+r' DONE\s*$',mark)
        return [dict(index=int(i),dead=d=="true",incap=k=="true") for i,d,k in re.findall(r'^'+nonce+r' (\d+) (true|false) (true|false)\s*$',common.read_since(mark),re.M)]

    def wipe_survivors():
        send('script ::hrDamage <- function(p) { if(p!=null && p.GetTeam()==2 && !p.IsDead()) p.TakeDamage(10000,0,Entities.FindByClassname(null,"worldspawn")) }')
        for _ in range(2):
            for first in range(1,33,8):
                send('script foreach(i in ['+','.join(map(str,range(first,first+8)))+']) hrDamage(PlayerInstanceFromIndex(i))')
            time.sleep(.5)

    def frozen(row, end):
        return all(row[k] == end[k] for k in end if k not in ("time", "label")) and row["end"] > row["start"] > 0

    def capture(label, wanted, end):
        set_cvar("ui_style_l4d", wanted)
        send("hideconsole")
        time.sleep(1.5)
        before = sample(label+"_before")
        if not frozen(before, end):
            raise RuntimeError("Result changed before capture: " + label)
        name = tag+"_"+label
        send("screenshot "+name)
        until = time.monotonic()+10
        png = out/(label+".png")
        while time.monotonic()<until:
            if proc.poll() is not None:
                raise RuntimeError("Owned process exited during capture")
            hits = list((game/"screenshots").glob(name+"*.tga"))
            if len(hits)>1:
                raise RuntimeError("Ambiguous TGA: "+label)
            if hits:
                try:
                    with Image.open(hits[0]) as im:
                        im.load()
                        if im.format != "TGA" or im.size != resolution:
                            raise RuntimeError("Invalid engine screenshot format/resolution")
                        rgb=im.convert("RGB")
                        if max(ImageStat.Stat(rgb.resize((64,36))).stddev)<4:
                            raise RuntimeError("Blank results frame")
                        pixel_hash=hashlib.sha256(rgb.tobytes()).hexdigest()
                        rgb.save(png,"PNG")
                    with Image.open(png) as decoded:
                        decoded.load()
                        if decoded.format!="PNG" or decoded.size!=resolution or hashlib.sha256(decoded.convert("RGB").tobytes()).hexdigest()!=pixel_hash:
                            raise RuntimeError("PNG roundtrip mismatch")
                    break
                except OSError:
                    pass
            time.sleep(.1)
        else:
            raise RuntimeError("No complete TGA: "+label)
        after=sample(label+"_after")
        if not frozen(after,end) or cvar("ui_style_l4d")!=wanted:
            raise RuntimeError("Result/style changed during capture")
        report["captures"][label]=dict(path=str(png), sha256=hashlib.sha256(png.read_bytes()).hexdigest(),
            tga_sha256=hashlib.sha256(hits[0].read_bytes()).hexdigest(), pixel_sha256=pixel_hash,
            before=before, after=after, style=wanted, visual_verified=False)
        print("CAPTURE "+str(png),flush=True)

    try:
        common.require_exclusive_game_session(root)
        for sock in held:
            sock.close()
        with (out/"stdout.log").open("wb") as stdout:
            proc=subprocess.Popen(command,cwd=root,stdout=stdout,stderr=subprocess.STDOUT)
            report["owned_pid"]=proc.pid
            if not common.wait_for_owned_listener(proc,console,args.startup_timeout):
                raise RuntimeError("Owned netconsole not ready")
            conn=common.PersistentConsole(password,console,proc)
            until=time.monotonic()+args.startup_timeout
            while time.monotonic()<until:
                try:
                    initial=sample("setup")
                    if initial["team"]==2 and initial["end"]==0:
                        host=initial["host"]
                        break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                time.sleep(.5)
            else:
                raise RuntimeError("No initial survivor in requested mode")
            send("sv_cheats 1; sb_all_bot_game 1; sb_stop 1; sb_dont_shoot 1; gameui_hide; hideconsole")
            names=("survival_round_start",) if mode=="survival" else ()
            # Keep command lines short and avoid semicolons inside script.
            if names:
                send('script ::hrEvents <- {}')
                for n in names:
                    send('script hrEvents.OnGameEvent_'+n+' <- function(params) { printl("'+tag+' EVENT '+n+'") }')
                send('script __CollectGameEventCallbacks(hrEvents)')
            if mode=="survival":
                set_cvar("survival_round_restart_delay",30)
                mark=offset()
                if initial["start"]!=0:
                    raise RuntimeError("Survival started before listener")
                send("survival_start")
                event("survival_round_start",mark,20)
                started=wait("survival_active",lambda s:s["start"]>0 and s["end"]==0,15)
                wait("survival_elapsed",lambda s:s["start"]==started["start"] and s["end"]==0 and s["time"]-s["start"]>=8,20)
                send('script ::hrDamage <- function(p) { if(p!=null && p.GetTeam()==2 && !p.IsDead()) p.TakeDamage(10000,0,Entities.FindByClassname(null,"worldspawn")) }')
                for _ in range(2):
                    for first in range(1,33,8):
                        send('script foreach(i in ['+','.join(map(str,range(first,first+8)))+']) hrDamage(PlayerInstanceFromIndex(i))')
                    time.sleep(.5)
                ended=wait("survival_ended",lambda s:s["start"]==started["start"] and s["end"]>s["start"] and s["best"]>0 and s["record"]>0,20)
                if abs(ended["best"]-(ended["end"]-ended["start"]))>.15 or abs(ended["record"]-ended["best"])>.15:
                    raise RuntimeError("Survival result record disagrees with frozen clock")
                time.sleep(1.5)  # Native deferred ShowResults(true).
                for wanted in (1,2):
                    capture(f"style{wanted}_survival_results",wanted,ended)
                restarted=wait("survival_restarted",lambda s:s["start"]==0 and s["end"]==0,60)
                if abs(restarted["best"]-ended["best"])>.1 or abs(restarted["record"]-ended["record"])>.1:
                    raise RuntimeError("Survival record changed at real restart")
            elif mode=="scavenge":
                # Delays must be set before OnRoundEnd reserves restart;
                # initial-time changes only affect subsequent round starts.
                register_end_listener()
                set_cvar("scavenge_round_restart_delay",45)
                set_cvar("scavenge_round_restart_delay_tied",45)
                set_cvar("scavenge_match_finished_delay",45)
                set_cvar("scavenge_round_initial_time",35)
                first_result=None
                for second in (False,True):
                    ready=wait("scavenge_ready_or_active",lambda s:s["second"]==second and s["end"]==0,100)
                    if second and (ready["round"]!=first_result["round"] or ready["flipped"]==first_result["flipped"] or ready["match"]!=first_result["match"]):
                        raise RuntimeError("Incorrect half restart/score retention")
                    mark=offset()
                    register_end_listener()
                    if ready["start"]==0:
                        send("scavenge_start")
                    active=wait("scavenge_active",lambda s:s["second"]==second and s["start"]>0 and s["end"]==0 and s["remaining"]>0,25)
                    report.setdefault("start_readbacks",[]).append(dict(half=int(second)+1,auto_started=ready["start"]>0,state=active))
                    # Positive remaining time is valid for the native wipe
                    # path. Require the actual round_end reason, not the
                    # absent pseudo-event scavenge_timer_expired.
                    ended=wait("scavenge_ended",lambda s:s["second"]==second and s["start"]==active["start"] and s["end"]>s["start"],150)
                    ev=end_event(mark,(9,10,12) if second else (9,),active["start"])
                    if abs(ev["time"]-ended["end"])>.15:
                        raise RuntimeError("Scavenge round_end clock mismatch")
                    roster=survivor_roster()
                    wiped=bool(roster) and all(p["dead"] or p["incap"] for p in roster)
                    if ended["remaining"]>.1 and not wiped:
                        raise RuntimeError("Positive remaining clock without verified survivor wipe")
                    scoring=int(ended["flipped"])
                    if ended["team_times"][scoring]<=0:
                        raise RuntimeError("Missing committed half time")
                    report.setdefault("scavenge_end_evidence",[]).append(dict(half=int(second)+1,kind="wipe" if ended["remaining"]>.1 else "timer_expiry",roster=roster,event=ev,state=ended))
                    if second:
                        delta=[a-b for a,b in zip(ended["match"],first_result["match"])]
                        if delta not in ([1,0],[0,1],[1,1]) or ended["team_times"][1-scoring]!=first_result["team_times"][1-scoring]:
                            raise RuntimeError("Second-half result did not commit match points")
                    else:
                        if ended["match"]!=ready["match"]:
                            raise RuntimeError("First half committed match points prematurely")
                        first_result=ended
                    for wanted in (1,2):
                        capture(f"style{wanted}_scavenge_{'results' if second else 'halftime'}",wanted,ended)
            else:
                register_end_listener()
                set_cvar("versus_round_restarttimer",45)
                set_cvar("versus_round_restarttimer_finale",45)
                mark=offset()
                active=sample("versus_start_check")
                for _ in range(15):
                    if active["start"]>0 and active["end"]==0:
                        break
                    send("director_force_versus_start")
                    time.sleep(1)
                    active=sample("versus_start_check")
                else:
                    raise RuntimeError("No real Versus start")
                wipe_survivors()
                ended=wait("versus_ended",lambda s:s["start"]==active["start"] and s["end"]>s["start"],20)
                ev=end_event(mark,(5,),active["start"])
                roster=survivor_roster()
                if not roster or not all(p["dead"] or p["incap"] for p in roster) or abs(ev["time"]-ended["end"])>.15:
                    raise RuntimeError("Versus wipe/result not confirmed")
                report["versus_end_evidence"]=dict(roster=roster,event=ev,state=ended)
                for wanted in (1,2):
                    capture(f"style{wanted}_versus_results",wanted,ended)
            report["success"]=True
    except Exception as exc:
        report["errors"].append(str(exc))
    finally:
        for sock in held:
            sock.close()
        if proc and proc.poll() is None:
            if conn:
                try:
                    for name,value in originals.items():
                        send(f"{name} {value:g}")
                        if abs(cvar(name)-value)>.01:
                            raise RuntimeError("Cvar restore mismatch: "+name)
                    send("quit")
                    proc.wait(timeout=10)
                except (RuntimeError,OSError,subprocess.SubprocessError) as exc:
                    report["errors"].append("Cleanup: "+str(exc))
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=10)
        if conn:
            conn.close()
        if proc and proc.poll() is not None:
            try:
                common.require_exclusive_game_session(root)
                for path,data in configs.items():
                    if data is None:
                        if path.exists(): path.unlink()
                    elif not path.exists() or path.read_bytes()!=data:
                        path.write_bytes(data)
                    if (path.read_bytes() if path.exists() else None)!=data:
                        raise RuntimeError("Config restore mismatch: "+str(path))
                report["config_restored"]=True
            except (RuntimeError,OSError,subprocess.SubprocessError) as exc:
                report["errors"].append("Config restore: "+str(exc))
        common.LOG=old_log
        report["success"]=report["success"] and not report["errors"]
        report["exit_code"]=proc.poll() if proc else None
        (out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
        print(str(out/"report.json"),flush=True)
    return report["success"]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--guard-only",action="store_true")
    parser.add_argument("--modes",nargs="+",choices=("survival","scavenge","versus"),default=("survival","scavenge"))
    parser.add_argument("--resolution",nargs=2,type=int,default=(1280,720))
    parser.add_argument("--startup-timeout",type=int,default=120)
    args=parser.parse_args()
    if not all(320<=n<=7680 for n in args.resolution) or args.startup_timeout<=0:
        parser.error("Invalid resolution/timeout")
    root=common.GAME.resolve()
    try:
        common.require_exclusive_game_session(root)
    except (RuntimeError,OSError,subprocess.SubprocessError) as exc:
        print("BLOCKED: "+str(exc))
        return 2
    if args.guard_only:
        print("PASS: guard-only; no launch")
        return 0
    results=[probe(root,mode,args) for mode in dict.fromkeys(args.modes)]
    return 0 if all(results) else 1


if __name__=="__main__":
    raise SystemExit(main())
