# KDE AI Usage

KDE System Monitor sensor source for OpenAI Codex quota usage.

This exposes Codex quota information as native KSystemStats sensors under the `codex` provider, so KDE System Monitor and Plasma System Monitor widgets can display it with the standard sensor faces.

## Data Source

This does not use the OpenAI Admin API. It follows the same approach as `opencode-codex-usage`: it reads OpenCode's ChatGPT/Codex auth file and probes Codex quota headers from ChatGPT's Codex backend.

Authenticate OpenCode first:

```bash
opencode
/connect
```

The plugin reads:

```text
$XDG_DATA_HOME/opencode/auth.json
```

or, by default:

```text
~/.local/share/opencode/auth.json
```

Override this path with:

```bash
OPENCODE_AUTH_PATH=/path/to/auth.json
```

## Sensors

Provider: `codex`

Sensors include:

```text
codex/quota/primary_used_percent
codex/quota/secondary_used_percent
codex/quota/primary_reset_seconds
codex/quota/secondary_reset_seconds
codex/quota/primary_window_minutes
codex/quota/secondary_window_minutes
codex/quota/probe_tokens
codex/status/status
codex/status/status_code
codex/status/plan
codex/status/profile
codex/status/last_update
codex/status/error
```

## Nix

### NixOS Flake Install

Add this repository as a flake input:

```nix
{
  inputs = {
    kde-codex-sensor.url = "github:Briaoeuidhtns/kde-codex-sensor";
  };
}
```

Add the package to your NixOS system packages:

```nix
{ inputs, pkgs, ... }:

{
  environment.systemPackages = [
    inputs.kde-codex-sensor.packages.${pkgs.system}.default
  ];
}
```

Rebuild and restart KSystemStats:

```bash
sudo nixos-rebuild switch --flake /path/to/your/nixos-config#your-host
systemctl --user restart plasma-ksystemstats.service
```

After OpenCode is connected with `/connect`, open KDE System Monitor and look for sensors under `Codex` / `codex`.

### Local Development

Enter a development shell:

```bash
nix develop
```

Build the package:

```bash
nix build
```

## Manual Build

```bash
cmake -B build -G Ninja
cmake --build build
```

Install with the usual CMake install flow for your KDE prefix.

## Notes

The sensor source probes every 10 minutes. Set `OPENCODE_CODEX_QUOTA_MODEL` to force a specific probe model; otherwise the plugin asks the Codex backend for the account's supported model list and uses the first returned model.
