import Lake
open Lake DSL

package «mini-sil-level-determination-lopa» where
  -- SIL Level Determination using Layer of Protection Analysis (LOPA)
  -- Reference: IEC 61511-3:2016 Annex F, CCPS LOPA (2001)
  -- Lean 4 formalization covering L1-L9 knowledge levels

@[default_target]
lean_lib LopaFormal where
  -- Core LOPA formalization library
  -- Source files form a comprehensive verification of
  -- SIL determination via Layer of Protection Analysis
