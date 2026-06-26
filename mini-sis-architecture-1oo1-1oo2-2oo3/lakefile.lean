import Lake
open Lake DSL

package «mini-sis-architecture-1oo1-1oo2-2oo3» where
  srcDir := "src"

@[default_target]
lean_lib «SisArchFormal» where

require mathlib from git
  "https://github.com/leanprover-community/mathlib4.git"
