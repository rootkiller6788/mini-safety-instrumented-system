import Lake
open Lake DSL

package «mini-iec61508-functional-safety» where
  precompileModules := true

@[default_target]
lean_lib Iec61508
