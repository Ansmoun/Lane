# Catálogo de paletas

Paletas disponibles en `palettes/` para la clave `theme.palette` de
la config compartida (`~/.config/lane/desktop.lua`, que edita
`lane-control`). `theme.load()` (LaneTK) las aplica en caliente vía
`config.watch`: cambiar la clave recolorea barra, launcher y apps
sin tocar código.

Cada archivo define `meta.name`, `colors` (bg, fg, accent, urgent),
`semantic` (warn/crit/muted/ghost/calendario) y `telemetry`
(cpu/ram/gpu/disk/red/temp/bright/volume/battery).

| clave (`theme.palette`) | nombre | bg | fg | accent | urgent |
|---|---|---|---|---|---|
| `ayu` | Ayu Dark | `#0b0e14` | `#bfbdb6` | `#e6b450` | `#f07178` |
| `catppuccin` | Catppuccin | `#1e1e2e` | `#cdd6f4` | `#cba6f7` | `#f38ba8` |
| `dracula` | Dracula | `#282a36` | `#f8f8f2` | `#bd93f9` | `#ff5555` |
| `everforest` | Everforest | `#2d353b` | `#d3c6aa` | `#a7c080` | `#e67e80` |
| `gruvbox-earth` | Gruvbox Earth | `#1d2021` | `#ebdbb2` | `#b57614` | `#9d0006` |
| `gruvbox-frost` | Gruvbox Frost | `#1d2021` | `#ebdbb2` | `#83a598` | `#fb4934` |
| `gruvbox-rainbow` | Gruvbox Rainbow | `#1d2021` | `#ebdbb2` | `#d79921` | `#cc241d` |
| `gruvbox-warm` | Gruvbox Warm | `#1d2021` | `#ebdbb2` | `#d79921` | `#cc241d` |
| `gruvsoft` | Gruvbox Soft | `#32302f` | `#ebdbb2` | `#d79921` | `#fb4934` |
| `kanagawa` | Kanagawa | `#1f1f28` | `#dcd7ba` | `#7e9cdb` | `#c34043` |
| `nord` | Nord | `#2e3440` | `#d8dee9` | `#88c0d0` | `#bf616a` |
| `onedark` | One Dark | `#282c34` | `#abb2bf` | `#61afef` | `#e06c75` |
| `rosepine` | Rosé Pine | `#191724` | `#e0def4` | `#c4a7e7` | `#eb6f92` |
| `tokyonight` | Tokyo Night | `#1a1b26` | `#c0caf5` | `#7aa2f7` | `#f7768e` |

## Uso

En `~/.config/lane/desktop.lua` (o desde `lane-control`, fila
`theme.palette`, catálogo con swatches):

    theme = { palette = "dracula" },

Si la paleta no existe en `palettes/`, `theme.load()` cae con gracia
al archivo legado `~/.config/lane/palette` y no rompe la barra.
