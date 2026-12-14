"""microTVM Project API for the host-driven CV32E40P Verilator target."""

import atexit
import json
import os
from pathlib import Path
import select
import shutil
import subprocess
import tarfile

from tvm.micro.project_api import server

HERE = Path(__file__).resolve().parent
MLF = HERE / "model.tar"
OPTIONS = [
    server.ProjectOption(name, type="str", optional=["generate_project"], help=help_text)
    for name, help_text in (
        ("simulator", "Path to the prebuilt Vcv32e40p_top on the worker."),
        ("gcc_prefix", "RV32 bare-metal GCC/newlib executable prefix."),
        ("corev_prefix", "CORE-V assembler executable prefix."),
        ("serial_number", "Tracker worker key supplied by the microTVM loader."),
    )
]

OPTIONS.append(
    server.ProjectOption(
        "verbose",
        type="bool",
        default=False,
        optional=["build"],
        help="Stream the firmware build output.",
    )
)


class Handler(server.ProjectAPIHandler):
    process = None

    def server_info_query(self, tvm_version):
        return server.ServerInfo("cv32e40p", not MLF.exists(), str(MLF), OPTIONS)

    def generate_project(self, model_library_format_path, standalone_crt_dir, project_dir, options):
        bench = HERE.parents[1] / "benchmarks/cv32e40p"
        project_dir.mkdir(parents=True)
        for name in (
            "Makefile",
            "platform.c",
            "corev_update.c",
            "corev.h",
            "crt_config.h",
            "microtvm_api_server.py",
        ):
            shutil.copy2(HERE / name, project_dir)
        for name in ("start.S", "firmware.ld", "kernels.S", "scalar.h"):
            shutil.copy2(bench / name, project_dir)
        shutil.copy2(model_library_format_path, project_dir / "model.tar")
        with tarfile.open(model_library_format_path) as archive:
            for member in archive:
                path = Path(member.name)
                if (
                    path.is_absolute()
                    or ".." in path.parts
                    or not (member.isdir() or member.isfile())
                ):
                    raise ValueError(f"Unsupported MLF entry: {member.name}")
                archive.extract(member, project_dir / "model")
        for part in ("src", "include"):
            shutil.copytree(standalone_crt_dir / part, project_dir / "crt" / part)
        settings = {
            "simulator": options.get("simulator")
            or os.getenv("CV32_SIMULATOR")
            or str(bench / "build/obj/Vcv32e40p_top"),
            "gcc_prefix": options.get("gcc_prefix")
            or os.getenv("CV32_GCC_PREFIX", "riscv32-unknown-elf-"),
            "corev_prefix": options.get("corev_prefix")
            or os.getenv("COREV_PREFIX", "riscv32-corev-elf-"),
        }
        (project_dir / "settings.json").write_text(json.dumps(settings))

    def build(self, options):
        settings = json.loads((HERE / "settings.json").read_text())
        command = [
            "make",
            "-j4",
            "firmware.bin",
            "GCC_PREFIX=" + settings["gcc_prefix"],
            "COREV_PREFIX=" + settings["corev_prefix"],
        ]
        result = subprocess.run(
            command,
            cwd=HERE,
            stdout=None if options.get("verbose") else subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        if result.returncode:
            raise RuntimeError(result.stdout or f"Firmware build exited with {result.returncode}")

    def flash(self, options):
        # The RTL harness loads the image when the subprocess starts.
        if not (HERE / "firmware.bin").is_file():
            raise FileNotFoundError("Build firmware.bin before opening the simulated target")

    def open_transport(self, options):
        settings = json.loads((HERE / "settings.json").read_text())
        self.process = subprocess.Popen(
            [settings["simulator"], str(HERE / "firmware.bin"), "--rpc"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            bufsize=0,
        )
        atexit.register(self.close_transport)
        for stream in (self.process.stdin, self.process.stdout):
            os.set_blocking(stream.fileno(), False)
        # CRT sends a session-termination frame after initializing its arena.
        # Leave it in the stream. Start the host handshake only once CRT is ready.
        if not select.select([self.process.stdout], [], [], 120)[0]:
            self.close_transport()
            raise server.IoTimeoutError("CV32 CRT startup timed out")
        return server.TransportTimeouts(1, 15, 120)

    def read_transport(self, n, timeout_sec):
        return server.read_with_timeout(self.process.stdout.fileno(), n, timeout_sec)

    def write_transport(self, data, timeout_sec):
        count = server.write_with_timeout(self.process.stdin.fileno(), data, timeout_sec)
        if count != len(data):
            # A partial frame cannot be retried from byte zero on this stream.
            self.close_transport()
            raise server.TransportClosedError("Timed out during a partial RPC frame")

    def close_transport(self):
        if self.process is not None:
            atexit.unregister(self.close_transport)
            self.process.terminate()
            self.process.wait()
            for stream in (self.process.stdin, self.process.stdout):
                try:
                    stream.close()
                except OSError:
                    pass  # read_with_timeout already closed the descriptor on EOF
            self.process = None


if __name__ == "__main__":
    server.main(Handler())
