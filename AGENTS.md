# DotaSharp

Always reply in English, including progress messages and final reports, even if
other documents mention another language for the planning assistant.
Use English for all code, comments, logs, documentation and commit messages.
Update `docs/HANDOFF.md` whenever a task changes the project status.
Target Dota 2 on Windows x64 with the dota2-fix Metamod fork.

Follow .github/workflows/build.yml. Install MSVC, Python, AMBuild and the
.NET 10.0.100 x64 SDK (host pack 10.0.0). Run metamod-source/support/checkout-deps.sh -s dota from
the parent workspace in Bash. In a fresh build directory under this repo run

```
python3 ../configure.py --sdks=dota --targets=x86_64 --hl2sdk-root=../.. --mms_path=../../metamod-source
ambuild
```

Check build/package against the workflow before distributing dotasharp-win64.

Codex codes, commits, pushes to main and waits for CI. Only when asked and
with Dota closed, Codex installs dotasharp-win64 and HelloPlugin from that
commit's successful CI run into game\dota. Codex never launches Dota.
The user tests locally with -insecure -console -dx11 (Vulkan crashes on this
machine) and sends the output to the planning assistant.
Never update Steam or Dota or edit gameinfo.gi.

Automation is unfinished. Executing the test CFG with exec showed no output
and console.log lacked DotaSharp responses. tests/ListenServer.ps1 is unused.
