"""Operator-only local allocator. No RPC or process-launch surface for game clients.

Run with --local-development. Production workers should implement Backend/ServerAllocator
using a secret manager and a reviewed provider adapter; the game server gets only a scoped proof.
"""
from __future__ import annotations
import argparse
from abc import ABC, abstractmethod
from dataclasses import dataclass
import json
import os
from pathlib import Path
import secrets
import subprocess
import tempfile
import time
import uuid

ROOT = Path(__file__).resolve().parents[1]
PROJECT_REF = "cgrwidizrbruqaturueb"
MAP = "/Game/Maps/CafeGameplay_V2"


class Backend(ABC):
    @abstractmethod
    def request_session(self, match_id: str) -> dict: ...
    @abstractmethod
    def claim(self, session_id: str, instance: str, nonce: str, proof: str) -> dict: ...
    @abstractmethod
    def status(self, session_id: str) -> dict: ...


class LocalCliBackend(Backend):
    """Uses the operator's already authenticated CLI, never passes its access token to UE.

    The claim SQL is briefly in a user-only temporary file in ignored Saved/, then deleted.
    Child CLI output is captured and never returned on errors (SQL context can contain secrets).
    """
    def __init__(self):
        if (ROOT / "supabase/.temp/project-ref").read_text().strip() != PROJECT_REF:
            raise RuntimeError("Unexpected linked project")
        self.directory = ROOT / "Saved/DedicatedServerValidation/Allocator"
        self.directory.mkdir(parents=True, exist_ok=True)

    def query(self, sql: str) -> list:
        descriptor, filename = tempfile.mkstemp(suffix=".sql", dir=self.directory)
        try:
            os.chmod(filename, 0o600)
            if os.name == "nt":
                # Remove inherited ACLs before writing a session proof to the file.
                who = subprocess.check_output(["whoami"], text=True).strip()
                secured = subprocess.run(["icacls", filename, "/inheritance:r", "/grant:r", who + ":F"], capture_output=True)
                if secured.returncode:
                    raise RuntimeError("Could not secure operator SQL file")
            with os.fdopen(descriptor, "w", encoding="utf-8") as stream:
                descriptor = -1
                stream.write(sql)
            result = subprocess.run(["npx.cmd", "--yes", "supabase@2.120.0", "db", "query", "--linked", "--file", filename, "-o", "json"], cwd=ROOT, capture_output=True, text=True, encoding="utf-8", timeout=60)
            if result.returncode:
                raise RuntimeError("Operator backend query failed; details suppressed")
            return json.loads(result.stdout)["rows"]
        finally:
            if descriptor != -1:
                os.close(descriptor)
            Path(filename).unlink(missing_ok=True)

    def request_session(self, match_id):
        match_id = str(uuid.UUID(match_id))
        return self.query(f"begin;set local role service_role;select public.allocate_match_server('{match_id}') as session;commit;")[0]["session"]

    def claim(self, session_id, instance, nonce, proof):
        session_id, instance, nonce = [str(uuid.UUID(v)) for v in (session_id, instance, nonce)]
        if len(proof) != 64 or any(c not in "0123456789abcdef" for c in proof):
            raise ValueError("Invalid proof")
        return self.query(f"begin;set local role service_role;select public.claim_match_server('{session_id}','{instance}','{nonce}','{proof}') as session;commit;")[0]["session"]

    def status(self, session_id):
        session_id = str(uuid.UUID(session_id))
        # Sweep is an explicit trusted worker operation, never a player heartbeat.
        return self.query(f"begin;set local role service_role;select public.expire_match_sessions();select to_jsonb(s) as session from public.match_sessions s where id='{session_id}';commit;")[0]["session"]

    def replace_pre_match(self, session_id):
        session_id = str(uuid.UUID(session_id))
        return self.query(f"begin;set local role service_role;select public.replace_pre_match_session('{session_id}') as session;commit;")[0]["session"]


@dataclass
class Allocation:
    session_id: str
    instance_id: str
    process: subprocess.Popen


class ServerAllocator(ABC):
    @abstractmethod
    def request_server(self, session: dict, instance: str, nonce: str, proof: str) -> Allocation: ...
    @abstractmethod
    def get_allocation_status(self, allocation: Allocation) -> str: ...
    @abstractmethod
    def terminate_server(self, allocation: Allocation) -> None: ...


class LocalProcessAllocator(ServerAllocator):
    def __init__(self, executable: Path, port=7777, editor_server=False, simulate_fixture=False, fixture_completion_delay=0):
        self.executable = executable.resolve(strict=True)
        if self.executable.suffix.lower() != ".exe" or not 1024 <= port <= 65535:
            raise ValueError("Invalid server configuration")
        self.port, self.editor_server, self.simulate_fixture = port, editor_server, simulate_fixture
        if not 0 <= fixture_completion_delay <= 300:
            raise ValueError("Invalid fixture completion delay")
        self.fixture_completion_delay = fixture_completion_delay
        self.active: dict[str, Allocation] = {}

    def request_server(self, session, instance, nonce, proof):
        sid = str(uuid.UUID(session["id"]))
        if sid in self.active:
            return self.active[sid]
        args = [str(self.executable)]
        if self.editor_server:
            args += [str(ROOT / "Dominonline.uproject")]
        args += [MAP, "-server", "-unattended", "-nosplash", "-nop4", "-NullRHI", "-NoSound", f"-port={self.port}", "-ServerHost=127.0.0.1", f"-TournamentId={uuid.UUID(session['tournament_id'])}", f"-TournamentMatchId={uuid.UUID(session['tournament_match_id'])}", f"-MatchSessionId={sid}", f"-ServerInstanceId={uuid.UUID(instance)}", f"-StartupNonce={uuid.UUID(nonce)}", f"-abslog={ROOT / 'Saved/DedicatedServerValidation/Allocator' / (sid + '.log')}"]
        if self.simulate_fixture:
            if os.environ.get("DOMINONLINE_TEST_TOURNAMENT_ID") != session["tournament_id"]:
                raise RuntimeError("Simulation requires exact disposable fixture context")
            args += ["-DominonlineDedicatedTest"]
            args += [f"-DominonlineDedicatedTestDelay={self.fixture_completion_delay}"]
        env = os.environ.copy()
        # Never inherit operator credentials into the game process.
        for key in list(env):
            if key.startswith("SUPABASE_") or key.startswith("DOMINONLINE_SERVER_") or key in {"DOMINONLINE_TEST_PASSWORD", "DOMINONLINE_TEST_EMAIL", "DOMINONLINE_DEV_JOIN"}:
                env.pop(key)
        env["DOMINONLINE_MATCH_SERVER_PROOF"] = proof
        process = subprocess.Popen(args, cwd=ROOT, env=env, creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        allocation = Allocation(sid, instance, process)
        self.active[sid] = allocation
        return allocation

    def get_allocation_status(self, allocation):
        return "running" if allocation.process.poll() is None else "exited"

    def terminate_server(self, allocation):
        if allocation.process.poll() is None:
            allocation.process.terminate()
            try:
                allocation.process.wait(timeout=15)
            except subprocess.TimeoutExpired:
                allocation.process.kill()
                allocation.process.wait(timeout=10)
        self.active.pop(allocation.session_id, None)


class FutureCloudAllocator(ServerAllocator):
    def request_server(self, *args):
        raise NotImplementedError("A reviewed hosting adapter is required")
    def get_allocation_status(self, *args):
        raise NotImplementedError("A reviewed hosting adapter is required")
    def terminate_server(self, *args):
        raise NotImplementedError("A reviewed hosting adapter is required")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--local-development", action="store_true", required=True)
    parser.add_argument("--match-id", required=True)
    parser.add_argument("--server-exe", type=Path, required=True)
    parser.add_argument("--editor-server", action="store_true")
    parser.add_argument("--simulate-fixture", action="store_true")
    parser.add_argument("--port", type=int, default=7777)
    parser.add_argument("--timeout", type=int, default=600)
    parser.add_argument("--replace-pre-match", help="Exact failed session UUID; refused once gameplay has started")
    parser.add_argument("--fixture-completion-delay", type=int, default=0)
    args = parser.parse_args()
    backend = LocalCliBackend()
    provider = LocalProcessAllocator(args.server_exe, args.port, args.editor_server, args.simulate_fixture, args.fixture_completion_delay)
    session = backend.replace_pre_match(args.replace_pre_match) if args.replace_pre_match else backend.request_session(args.match_id)
    if session["tournament_match_id"] != str(uuid.UUID(args.match_id)):
        raise RuntimeError("Replacement does not belong to the requested match")
    if session["status"] != "requested":
        raise RuntimeError("Existing allocation belongs to another worker; no duplicate process launched")
    instance, nonce, proof = str(uuid.uuid4()), str(uuid.uuid4()), secrets.token_hex(32)
    # Database claim serializes competing workers before either may create a process.
    session = backend.claim(session["id"], instance, nonce, proof)
    allocation = None
    completed = False
    try:
        allocation = provider.request_server(session, instance, nonce, proof)
        proof = ""
        deadline = time.monotonic() + args.timeout
        while time.monotonic() < deadline:
            # Once backend completion is known, observe the process before any
            # further CLI/network round trip can delay acknowledging its exit.
            if completed and provider.get_allocation_status(allocation) != "running":
                if allocation.process.returncode != 0:
                    raise RuntimeError("Server failed after completion; operator review required")
                return 0
            state = backend.status(session["id"])["status"]
            print(json.dumps({"session_id": session["id"], "state": state}), flush=True)
            if state == "completed":
                completed = True
                # The game process owns the result + completion ACK shutdown gate.
                # A completed database row alone never authorizes killing it.
                if provider.get_allocation_status(allocation) != "running":
                    if allocation.process.returncode != 0:
                        raise RuntimeError("Server failed after completion; operator review required")
                    return 0
            elif state in {"failed", "expired", "cancelled"}:
                return 1
            if provider.get_allocation_status(allocation) != "running":
                raise RuntimeError("Server exited; trusted stale sweep will mark the session for review")
            time.sleep(20)
        raise RuntimeError("Local allocator deadline reached; no result fabricated")
    finally:
        if allocation and not completed:
            provider.terminate_server(allocation)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (RuntimeError, ValueError, OSError, subprocess.SubprocessError):
        print("Allocator failed; credential-bearing details suppressed")
        raise SystemExit(1)
