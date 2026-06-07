from pathlib import Path

Import("env")

network_src = (
    Path(env.subst("$PROJECT_PACKAGES_DIR"))
    / "framework-arduinoespressif32"
    / "libraries"
    / "Network"
    / "src"
)

env.Append(CPPPATH=[str(network_src)])
