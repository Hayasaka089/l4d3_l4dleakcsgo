"""Exercise the installed game against Steam using an owned netconsole process.

Requires the user's running, authenticated Steam client and an idle game.
Does not log in another account or simulate remote players.
"""
import argparse
import json
import re
import secrets
import socket
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--output", required=True, type=Path)
    ap.add_argument("--game", type=Path, default=ROOT.parent/"game")
    args = ap.parse_args()
    game = args.game.resolve()
    running = subprocess.check_output(["tasklist", "/FI", "IMAGENAME eq left4dead3.exe", "/FO", "CSV", "/NH"], text=True, errors="replace")
    if '"left4dead3.exe"' in running.lower():
        raise SystemExit("Existing game process; not launching or closing it.")
    password = secrets.token_hex(16)
    log = game/"left4dead3"/f"steam_matrix_live_{secrets.token_hex(4)}.log"
    with socket.socket() as listener:
        listener.bind(("127.0.0.1",0))
        port = listener.getsockname()[1]
    report = {"log":str(log),"tests":[]}
    process = None
    conn = None
    def record(name, evidence, status="PASS"):
        report["tests"].append({"name":name,"status":status,"evidence":evidence})
        print(f"{status}: {name}: {evidence}",flush=True)
    def send(command):
        conn.sendall((command+"\n").encode("ascii"))
    def lines():
        return log.read_text(encoding="utf-8",errors="replace") if log.exists() else ""
    def wait(name, pattern, seconds=20, status=True, offset=0):
        deadline = time.monotonic()+seconds
        while time.monotonic()<deadline:
            if process.poll() is not None:
                raise RuntimeError(f"Game exited: {process.returncode}")
            send("terror_steam_probe status")
            time.sleep(1.2)
            match=re.search(pattern,lines()[offset:],re.MULTILINE)
            if match:
                record(name,match.group(0),"PASS" if status else "OBSERVED")
                return match
        record(name,"Timed out without matching log evidence","FAIL")
        raise RuntimeError(name)
    try:
        process=subprocess.Popen([str(game/"left4dead3.exe"),"-novid","-windowed","-w","800","-h","600","-console",
                                  "-terror_pause_probe","-netconport",str(port),"-netconpassword",password,
                                  "+con_logfile",log.name],cwd=game)
        deadline=time.monotonic()+45
        while time.monotonic()<deadline:
            if process.poll() is not None:
                raise RuntimeError("Game exited before netconsole startup")
            try:
                conn=socket.create_connection(("127.0.0.1",port),timeout=1)
                break
            except OSError:
                time.sleep(.5)
        if conn is None:
            raise RuntimeError("Netconsole unavailable")
        # Drain console output so the remote console cannot block on a full socket.
        import threading
        def drain():
            while True:
                try:
                    if not conn.recv(65536): break
                except OSError:
                    break
        threading.Thread(target=drain,daemon=True).start()
        conn.settimeout(None)
        send("PASS "+password)
        time.sleep(5)
        wait("Steam transport initialized",r"\[Steam P2P\] NetworkingMessages002 ready\.",20)
        wait("Initial empty session",r"STEAM_PROBE lobby=0 state= access= marker= schema= members=0 endpoint=0")
        off=len(lines())
        send("terror_pause_probe_start coop LIVE c1m1_hotel")
        m=wait("Private lobby and identity",r"STEAM_PROBE lobby=([1-9][0-9]+) state=lobby access=private marker=1 schema=1 members=1 endpoint=0",30,offset=off)
        lid=m.group(1)
        off=len(lines());send("terror_steam_probe public")
        wait("Public access with same lobby",rf"STEAM_PROBE lobby={lid} state=lobby access=public marker=1 schema=1 members=1 endpoint=0",offset=off)
        off=len(lines());send("terror_steam_probe browser")
        wait("Steam discovery callback",r"\[Matchmaking\] Public browser: Steam=[0-9]+, cached=[0-9]+, accepted=[0-9]+\.",25,status=False,offset=off)
        send("terror_steam_probe stop")
        off=len(lines());send("terror_pause_probe_start launch")
        wait("Actual P2P and UDP endpoint publication",r"\[Matchmaking\] Listen server published \(Steam P2P=1, UDP=1\)\.",125,offset=off)
        wait("Running game with same public lobby",rf"STEAM_PROBE lobby={lid} state=game access=public marker=1 schema=1 members=1 endpoint=1 p2p=1 udp=1",30,offset=off)
        off=len(lines());send("disconnect");time.sleep(3);send("terror_steam_probe close")
        wait("Close session",r"STEAM_PROBE lobby=0 state= access= marker= schema= members=0 endpoint=0",15,offset=off)
        off=len(lines());send("connect_lobby "+lid)
        wait("Closed lobby rejected by Steam",rf"\[Matchmaking\] Steam join result: lobby={lid}, response=2, ioFailure=0\.",35,offset=off)
        off=len(lines());send("terror_steam_probe close");time.sleep(1)
        wait("No stale session after rejected join",r"STEAM_PROBE lobby=0 state= access= marker= schema= members=0 endpoint=0",15,offset=off)
    except Exception as exc:
        report["error"]=str(exc)
        print("Runtime blocker:",exc,flush=True)
    finally:
        if conn is not None:
            try: send("terror_steam_probe stop");send("terror_steam_probe close");send("quit")
            except OSError: pass
            conn.close()
        if process is not None:
            try: process.wait(timeout=8)
            except subprocess.TimeoutExpired:
                process.terminate()
                process.wait(timeout=10)
        args.output.parent.mkdir(parents=True,exist_ok=True)
        args.output.write_text(json.dumps(report,indent=2),encoding="utf-8")
    return 1 if report.get("error") else 0


if __name__=="__main__":
    raise SystemExit(main())
