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

Own the verification loop. Commit and push to main, wait for a successful
build.yml run for the full commit SHA, then download dotasharp-win64 and
HelloPlugin from that run. Use tests/ListenServer.ps1 and the procedure in
docs/HANDOFF.md. Install into C:\Program Files (x86)\Steam\steamapps\common\dota 2 beta\game\dota.
Launch only a local game with -insecure -console and capture fresh console
output. Report the SHA, CI run, game build, per-check evidence and visual checks.
If Dota is running, ask the user to close it. Close only your own process.
Never update Steam or Dota or edit gameinfo.gi. Stop and report the exact
user action needed for missing tools, login, required updates or configuration
changes, or any step that cannot be automated reliably.
