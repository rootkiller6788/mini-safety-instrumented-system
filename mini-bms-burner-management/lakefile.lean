import Lake
open Lake DSL

package «mini-bms-burner-management» where

@[default_target]
lean_lib BmsVerification where
  srcDir := "."
