# CamEngine agent instructions

Use terminal commands and repository files to build and verify CamEngine. Cursor is the project's interactive editor. Run the commands in `.vscode/tasks.json` directly from the terminal for automated build verification. The verification runner reads the checked-in task and launch settings and checks the generated compiler databases.

Leave the user's desktop and editor session under their control. Do not launch or automate an editor or request desktop or editor control unless the user explicitly asks for interactive automation. When acceptance requires evidence from inside Cursor, record the check as unverified until the user supplies the evidence. Continue with terminal-based checks. [Verification playbook](docs/issues/verification.md#v02)
