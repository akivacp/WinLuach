# Release notes

When changing WinLuach, always update `CHANGELOG.md` with a concise, user-facing
summary under `Unreleased`. Group related changes and mention fixes as well as
new features. When preparing a release, move the entries to the matching version
heading and retain previous entries. Both release scripts upload the changelog
to GitHub alongside the executable.

Keep application dialogs modeless so users can continue interacting with windows
underneath. Avoid disabling owner windows. Manage dialog lifetimes and apply
changes safely when other windows remain interactive.
