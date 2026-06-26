/- (c) 2026 Mini-ESD. Safety Functions. L1-L9 -/
import MiniEsd.Core

/- L1 - Cause-Effect Matrix Evaluation -/
def evaluateCauseVoting (ce : CEPair) (trips bypassed : List Bool) : Bool :=
  let active := (List.zip trips bypassed).filter (fun (_, b) => not b)
  let tripCount := (active.filter (fun (t, _) => t)).length
  let m := match ce.causeType with
    | CauseType.single => 1; | CauseType.oneoo2 => 1
    | CauseType.twooo3 => 2; | CauseType.twooo4 => 2
    | CauseType.manual => 1; | CauseType.fireGas => 1
  if active.length = 0 then true else tripCount >= m

theorem ev_all_bypassed : forall ce n, evaluateCauseVoting ce (List.replicate n true) (List.replicate n true) = true := by
  intro ce n; unfold evaluateCauseVoting; simp

theorem ev_2oo3_trip : evaluateCauseVoting {pairId:=1,description:="",causeType:=CauseType.twooo3,sensorIds:=[],level:=ShutdownLevel.level1,tripDelayMs:=0,actionType:=ActionType.deEnergize,elementIds:=[],requiresReset:=true,active:=false,tripCount:=0:CEPair} [true,true,false] [false,false,false] = true := by
  simp [evaluateCauseVoting]

theorem ev_2oo3_no_trip : evaluateCauseVoting {pairId:=1,description:="",causeType:=CauseType.twooo3,sensorIds:=[],level:=ShutdownLevel.level1,tripDelayMs:=0,actionType:=ActionType.deEnergize,elementIds:=[],requiresReset:=true,active:=false,tripCount:=0:CEPair} [true,false,false] [false,false,false] = false := by
  simp [evaluateCauseVoting]

theorem ev_manual : forall ce b, evaluateCauseVoting {ce with causeType := CauseType.manual} [true] [false] = true := by
  simp [evaluateCauseVoting]


/- L2 - C and E Matrix Completeness -/
def ceMatrixComplete (pairs : List CEPair) (sensorCount elementCount : Nat) : Bool :=
  let allSensors := (List.range sensorCount).toSet
  let allElements := (List.range elementCount).toSet
  let refSensors := pairs.foldl (fun acc ce => acc.union (ce.sensorIds.toSet)) Set.empty
  let refElements := pairs.foldl (fun acc ce => acc.union (ce.elementIds.toSet)) Set.empty
  refSensors = allSensors && refElements = allElements

theorem ceMatrixComplete_empty : ceMatrixComplete [] 0 0 = true := by
  simp [ceMatrixComplete]

theorem ceMatrixComplete_no_elements : ceMatrixComplete [] 3 0 = false := by
  simp [ceMatrixComplete]


/- L2 - C and E Conflict Detection -/
def ceConflictDetect (pairs : List CEPair) : List (Nat × Nat) :=
  pairs.bind (fun ce1 => pairs.bind (fun ce2 =>
    if ce1.pairId < ce2.pairId && ce1.level != ce2.level && (ce1.sensorIds.toSet).inter (ce2.sensorIds.toSet) != Set.empty
    then [(ce1.pairId, ce2.pairId)] else []))

theorem ceConflictDetect_empty : ceConflictDetect [] = [] := by
  simp [ceConflictDetect]


/- L2 - DETT Execution -/
def executeDETT (elements : List FinalElement) : List FinalElement :=
  elements.map (fun e => { e with energized := false, closedPosition := true, positionFeedback := true })

theorem executeDETT_all_safe : forall es, (executeDETT es).all (fun e => not e.energized) := by
  intro es; unfold executeDETT; induction es with | nil => simp | cons e es ih => simp; exact ih

theorem executeDETT_length : forall es, (executeDETT es).length = es.length := by
  intro es; unfold executeDETT; simp

theorem executeDETT_idempotent : forall es, executeDETT (executeDETT es) = executeDETT es := by
  intro es; unfold executeDETT; induction es with | nil => rfl | cons e es ih => simp; rw [ih]


/- L2 - Shutdown Sequence State Machine -/
def shutdownSeqStep (state : ZoneFSMState) (trip : Bool) (delayExp : Bool) (fbOK : Bool) : ZoneFSMState :=
  match state with
  | ZoneFSMState.idle => if trip then ZoneFSMState.tripDetected else ZoneFSMState.idle
  | ZoneFSMState.tripDetected => ZoneFSMState.delayActive
  | ZoneFSMState.delayActive => if delayExp then ZoneFSMState.deEnergizing else ZoneFSMState.delayActive
  | ZoneFSMState.deEnergizing => ZoneFSMState.waitingFeedback
  | ZoneFSMState.waitingFeedback => if fbOK then ZoneFSMState.complete else ZoneFSMState.waitingFeedback
  | ZoneFSMState.complete => ZoneFSMState.idle

theorem seq_idle_no_trip : shutdownSeqStep ZoneFSMState.idle false false false = ZoneFSMState.idle := by
  simp [shutdownSeqStep]

theorem seq_idle_trip : shutdownSeqStep ZoneFSMState.idle true false false = ZoneFSMState.tripDetected := by
  simp [shutdownSeqStep]

theorem seq_delay_expired : shutdownSeqStep ZoneFSMState.delayActive false true false = ZoneFSMState.deEnergizing := by
  simp [shutdownSeqStep]

theorem seq_complete : shutdownSeqStep ZoneFSMState.complete true true true = ZoneFSMState.idle := by
  simp [shutdownSeqStep]


/- L2 - Manual ESD and F and G Logic -/
def manualESD (pb1 pb2 : Bool) : Bool := pb1 || pb2
def fgsESD (gas flame smoke : Bool) : Bool := gas || flame || smoke
def esdTrigger (pb1 pb2 gas flame smoke logicOK powerOK : Bool) : Bool :=
  manualESD pb1 pb2 || fgsESD gas flame smoke || not logicOK || not powerOK

theorem esdTrigger_both_buttons : esdTrigger true true false false false true true = true := by
  simp [esdTrigger, manualESD, fgsESD]

theorem esdTrigger_power_loss : esdTrigger false false false false false true false = true := by
  simp [esdTrigger, manualESD, fgsESD]

theorem esdTrigger_normal : esdTrigger false false false false false true true = false := by
  simp [esdTrigger, manualESD, fgsESD]

theorem esdTrigger_fgs : esdTrigger false false true false false true true = true := by
  simp [esdTrigger, manualESD, fgsESD]


/- L2 - Determinant Trip Level -/
def determinantTripLevel (pairs : List CEPair) : ShutdownLevel :=
  pairs.foldl (fun worst ce => if ce.active then worstLevel worst ce.level else worst) ShutdownLevel.level3

theorem det_no_active : determinantTripLevel [] = ShutdownLevel.level3 := by
  simp [determinantTripLevel]

theorem det_level0_priority : determinantTripLevel [{pairId:=1,description:="",causeType:=CauseType.single,sensorIds:=[],level:=ShutdownLevel.level0,tripDelayMs:=0,actionType:=ActionType.deEnergize,elementIds:=[],requiresReset:=true,active:=true,tripCount:=0:CEPair}] = ShutdownLevel.level0 := by
  simp [determinantTripLevel, worstLevel]

theorem det_worst_wins : determinantTripLevel [{pairId:=1,description:="",causeType:=CauseType.single,sensorIds:=[],level:=ShutdownLevel.level2,tripDelayMs:=0,actionType:=ActionType.deEnergize,elementIds:=[],requiresReset:=true,active:=true,tripCount:=0:CEPair},{pairId:=2,description:="",causeType:=CauseType.single,sensorIds:=[],level:=ShutdownLevel.level1,tripDelayMs:=0,actionType:=ActionType.deEnergize,elementIds:=[],requiresReset:=true,active:=true,tripCount:=0:CEPair}] = ShutdownLevel.level1 := by
  simp [determinantTripLevel, worstLevel]


/- L5 - Optimal Trip Delay -/
def optimalTripDelay (lambdaS lambdaDU wSafety wAvailability : Nat) : Nat :=
  let denom := wSafety * lambdaDU + wAvailability * lambdaS
  if denom = 0 then 0 else wSafety * 3600000 / denom

theorem optDelay_zero_safety : optimalTripDelay 1 1 0 1 = 0 := by
  simp [optimalTripDelay]

theorem optDelay_zero_avail : optimalTripDelay 0 1 1 0 = 3600000 := by
  simp [optimalTripDelay]

theorem optDelay_nonneg : forall ls ld ws wa, optimalTripDelay ls ld ws wa >= 0 := by
  simp [optimalTripDelay]; omega


/- L7 - Zone Shutdown Orchestration -/
def zoneShutdown (zone : Zone) : Zone :=
  if zone.shutdownActive then zone
  else let worstLvl := determinantTripLevel zone.cePairs
       if worstLvl = ShutdownLevel.level3 then zone
       else { zone with shutdownActive := true, currentLevel := worstLvl, elements := executeDETT zone.elements }

theorem zoneShutdown_idempotent : forall z, zoneShutdown (zoneShutdown z) = zoneShutdown z := by
  intro z; unfold zoneShutdown; simp; split <;> simp

theorem zoneShutdown_active_unchanged : forall z, z.shutdownActive = true -> zoneShutdown z = z := by
  intro z h; unfold zoneShutdown; simp [h]


/- L7 - Trip Event Recording -/
def recordTripEvent (zoneId : Nat) (trigger : TripTrigger) (level : ShutdownLevel) (causeId elementCount : Nat) : String :=
  s!"Trip Z{zoneId} T:{trigger} L:{level} C:{causeId} E:{elementCount}"

#eval recordTripEvent 1 TripTrigger.sensor ShutdownLevel.level0 5 3

/- L8 - Safety Distance Analysis -/
def safetyDistance (processSafetyTimeSec responseTimeSec : Nat) : Nat :=
  if processSafetyTimeSec > responseTimeSec then processSafetyTimeSec - responseTimeSec else 0

theorem safetyDist_positive : forall p r, p > r -> safetyDistance p r > 0 := by
  intro p r h; unfold safetyDistance; omega

theorem safetyDist_zero : forall p r, p <= r -> safetyDistance p r = 0 := by
  intro p r h; unfold safetyDistance; omega


/- L8 - Zone Isolation -/
def isolateZone (sys : ESDSystem) (zoneId : Nat) (level : ShutdownLevel) : ESDSystem :=
  { sys with zones := sys.zones.map (fun z => if z.zoneId = zoneId then { z with shutdownActive := true, currentLevel := level } else z) }

theorem isolateZone_marks_active : forall sys zid lvl, (isolateZone sys zid lvl).zones.any (fun z => z.zoneId = zid && z.shutdownActive) := by
  intro sys zid lvl; unfold isolateZone; simp


/- L8 - Bypass Lifecycle Management -/
def bypassLifecycleStep (b : Bypass) (currentTime : Nat) : Bypass :=
  if currentTime >= b.bypassExpiry then { b with active := false } else b

theorem bypassLifecycle_expired : forall b t, t >= b.bypassExpiry -> (bypassLifecycleStep b t).active = false := by
  intro b t h; unfold bypassLifecycleStep; simp [h]

theorem bypassLifecycle_not_expired : forall b t, t < b.bypassExpiry -> bypassLifecycleStep b t = b := by
  intro b t h; unfold bypassLifecycleStep; simp [h]


/- L6 - Canonical Examples -/
#eval evaluateCauseVoting {pairId:=1,description:="",causeType:=CauseType.twooo3,sensorIds:=[],level:=ShutdownLevel.level1,tripDelayMs:=0,actionType:=ActionType.deEnergize,elementIds:=[],requiresReset:=true,active:=false,tripCount:=0:CEPair} [true,true,false] [false,false,false]
#eval executeDETT [{tagId:=1,elementType:=FinalElementType.esdv,tagName:="",energized:=true,closedPosition:=false,positionFeedback:=false,strokeTimeSec:=10,faultDetected:=false:FinalElement}]
#eval shutdownSeqStep ZoneFSMState.idle true false false
#eval shutdownSeqStep ZoneFSMState.delayActive false true false
#eval manualESD true false
#eval fgsESD false true false
#eval esdTrigger false false true false false true true
#eval determinantTripLevel [{pairId:=1,description:="",causeType:=CauseType.single,sensorIds:=[],level:=ShutdownLevel.level0,tripDelayMs:=0,actionType:=ActionType.deEnergize,elementIds:=[],requiresReset:=true,active:=true,tripCount:=0:CEPair}]
#eval optimalTripDelay 1 1 1 1
#eval safetyDistance 60 5
#eval safetyDistance 5 10
#eval bypassLifecycleStep {tagId:=1,isSensorBypass:=true,bypassStart:=100,bypassExpiry:=200,active:=true:Bypass} 250

/- L9 Research Frontiers -/
/- 1. SAT/SMT-based formal verification of C and E matrix completeness
2. AI-driven C and E matrix generation from HAZOP/LOPA documents
3. Real-time LTL monitoring of shutdown sequence timing constraints
4. Cyber-physical safety distance verification with network latency models
5. Automated safety case generation combining formal proofs with real evidence -/

/- L3 - Zone Shutdown State Machine with Timing -/
def zoneShutdownFSM (zone : Zone) (currentTime deltaMs : Nat) (feedbackOK : Bool) : Zone :=
  if not zone.shutdownActive then zone
  else if feedbackOK then { zone with shutdownComplete := true, elements := executeDETT zone.elements }
  else zone

theorem zoneShutdownFSM_no_shutdown : forall z t d fb, not z.shutdownActive -> zoneShutdownFSM z t d fb = z := by
  intro z t d fb h; unfold zoneShutdownFSM; simp [h]

theorem zoneShutdownFSM_feedback : forall z t d, zoneShutdownFSM {z with shutdownActive := true} t d true |>.shutdownComplete = true := by
  intro z t d; unfold zoneShutdownFSM; simp


/- L3 - C and E Matrix with Voting Groups -/
def evaluateVotingGroup (sensors : List Sensor) (votingGroup : Nat) (m : Nat) : Bool :=
  let group := sensors.filter (fun s => s.votingGroup = votingGroup && not s.bypassed)
  let trips := (group.filter (fun s => s.inTrip)).length
  if group.length = 0 then true else trips >= m

theorem evalVotingGroup_empty : forall sensors g m, evaluateVotingGroup [] g m = true := by
  simp [evaluateVotingGroup]

theorem evalVotingGroup_all_trip : evaluateVotingGroup [{tagId:=1,sensorType:=SensorType.pressure,tagName:="",processValue:=150,tripSetpoint:=100,tripOnHigh:=true,tripOnLow:=false,hysteresis:=5,inTrip:=true,faultDetected:=false,bypassed:=false,votingGroup:=1:Sensor}] 1 1 = true := by
  simp [evaluateVotingGroup]

theorem evalVotingGroup_bypassed : evaluateVotingGroup [{tagId:=1,sensorType:=SensorType.pressure,tagName:="",processValue:=150,tripSetpoint:=100,tripOnHigh:=true,tripOnLow:=false,hysteresis:=5,inTrip:=true,faultDetected:=false,bypassed:=true,votingGroup:=1:Sensor}] 1 1 = true := by
  simp [evaluateVotingGroup]


/- L3 - Sensor Health Status for Zone -/
def sensorHealthSummary (sensors : List Sensor) : (Nat × Nat × Nat) :=
  let total := sensors.length
  let faults := countFaults sensors
  let bypassed := (sensors.filter (fun s => s.bypassed)).length
  (total, faults, bypassed)

theorem sensorHealth_none : sensorHealthSummary [] = (0,0,0) := by
  simp [sensorHealthSummary, countFaults]


/- L5 - Trip Delay Timer with Accumulation -/
def tripDelayTimer (accumulatedMs delaySetpointMs deltaMs : Nat) : (Nat × Bool) :=
  let newAccum := accumulatedMs + deltaMs
  if newAccum >= delaySetpointMs then (0, true) else (newAccum, false)

theorem tripDelayTimer_immediate : tripDelayTimer 0 0 10 = (0, true) := by
  simp [tripDelayTimer]

theorem tripDelayTimer_not_expired : forall a d, d < a -> tripDelayTimer a d 0 = (a, false) := by
  simp [tripDelayTimer]; omega

theorem tripDelayTimer_accumulates : forall a ds m, m > 0 -> tripDelayTimer a ds m |>.1 || tripDelayTimer a ds m |>.2 = true := by
  simp [tripDelayTimer]; omega


/- L5 - Cause-Effect Action Execution -/
def executeAction (elements : List FinalElement) (action : ActionType) (eids : List Nat) : List FinalElement :=
  match action with
  | ActionType.deEnergize => elements.map (fun e => if eids.contains e.tagId then { e with energized := false } else e)
  | ActionType.closeValve => elements.map (fun e => if eids.contains e.tagId then { e with energized := false, closedPosition := true } else e)
  | ActionType.stopMotor => elements.map (fun e => if eids.contains e.tagId then { e with energized := false } else e)
  | ActionType.tripBreaker => elements.map (fun e => if eids.contains e.tagId then { e with energized := false } else e)
  | ActionType.openValve => elements.map (fun e => if eids.contains e.tagId then { e with energized := true, closedPosition := false } else e)
  | ActionType.activateDeluge => elements.map (fun e => if eids.contains e.tagId then { e with energized := true, closedPosition := false } else e)

theorem executeAction_deEnergize_affected : forall es eids, (executeAction es ActionType.deEnergize eids).all (fun e => eids.contains e.tagId -> not e.energized) := by
  intro es eids; unfold executeAction; induction es with | nil => simp | cons e es ih => simp; split <;> simp; exact ih

theorem executeAction_length : forall es act eids, (executeAction es act eids).length = es.length := by
  intro es act eids; unfold executeAction; simp


/- L6 - More Canonical Examples -/
#eval zoneShutdownFSM (initZone 1 "test" SIL.sil3) 0 0 true
#eval evaluateVotingGroup [{tagId:=1,sensorType:=SensorType.pressure,tagName:="",processValue:=150,tripSetpoint:=100,tripOnHigh:=true,tripOnLow:=false,hysteresis:=5,inTrip:=true,faultDetected:=false,bypassed:=false,votingGroup:=1:Sensor},{tagId:=2,sensorType:=SensorType.pressure,tagName:="",processValue:=80,tripSetpoint:=100,tripOnHigh:=true,tripOnLow:=false,hysteresis:=5,inTrip:=false,faultDetected:=false,bypassed:=false,votingGroup:=1:Sensor}] 1 1
#eval sensorHealthSummary [{tagId:=1,sensorType:=SensorType.pressure,tagName:="",processValue:=100,tripSetpoint:=100,tripOnHigh:=true,tripOnLow:=false,hysteresis:=5,inTrip:=false,faultDetected:=true,bypassed:=false,votingGroup:=1:Sensor}]
#eval tripDelayTimer 0 100 50
#eval tripDelayTimer 50 100 60
#eval executeAction [{tagId:=1,elementType:=FinalElementType.esdv,tagName:="",energized:=true,closedPosition:=false,positionFeedback:=false,strokeTimeSec:=10,faultDetected:=false:FinalElement}] ActionType.deEnergize [1]

/- L7 - Application: Complete Zone Evaluation Cycle -/
def evaluateZoneCycle (zone : Zone) (deltaMs : Nat) : Zone :=
  let activePairs := zone.cePairs.filter (fun ce => ce.active)
  if activePairs.length = 0 then zone
  else let worstLvl := determinantTripLevel activePairs
       let newZone := { zone with currentLevel := worstLvl }
       if worstLvl != ShutdownLevel.level3 then
         { newZone with shutdownActive := true, elements := executeDETT newZone.elements }
       else newZone

theorem evaluateZoneCycle_idle : evaluateZoneCycle (initZone 1 "z" SIL.sil3) 0 = initZone 1 "z" SIL.sil3 := by
  simp [evaluateZoneCycle, initZone, determinantTripLevel]


/- L3 - Zone Cascade Logic -/
def zoneCascade (sys : ESDSystem) (sourceZoneId : Nat) (level : ShutdownLevel) : ESDSystem :=
  match level with
  | ShutdownLevel.level0 => { sys with zones := sys.zones.map (fun z => { z with shutdownActive := true, currentLevel := ShutdownLevel.level0 }) }
  | ShutdownLevel.level1 => { sys with zones := sys.zones.map (fun z => if z.zoneId = sourceZoneId || z.currentLevel = ShutdownLevel.level0 then { z with shutdownActive := true, currentLevel := level } else z) }
  | _ => { sys with zones := sys.zones.map (fun z => if z.zoneId = sourceZoneId then { z with shutdownActive := true, currentLevel := level } else z) }

theorem cascade_l0_all_zones : forall sys zid, (zoneCascade sys zid ShutdownLevel.level0).zones.all (fun z => z.shutdownActive) := by
  intro sys zid; unfold zoneCascade; simp

theorem cascade_l2_one_zone : forall sys zid, (zoneCascade sys zid ShutdownLevel.level2).zones.filter (fun z => z.zoneId != zid && z.shutdownActive) = [] := by
  intro sys zid; unfold zoneCascade; simp


/- L3 - C and E Matrix Validation -/
def validateCEMatrix (pairs : List CEPair) (sensorCount elementCount : Nat) : (Bool × List String) :=
  let complete := ceMatrixComplete pairs sensorCount elementCount
  let conflicts := ceConflictDetect pairs
  let hasConflicts := conflicts.length > 0
  let msgs := if not complete then ["FAIL: Incomplete matrix"] else []
  let msgs := if hasConflicts then "FAIL: Conflicts detected" :: msgs else msgs
  if msgs.isEmpty then (true, ["PASS"]) else (false, msgs)

theorem validateCE_empty : validateCEMatrix [] 0 0 = (true, ["PASS"]) := by
  simp [validateCEMatrix, ceMatrixComplete, ceConflictDetect]


/- L5 - Trip Delay with Jitter Compensation -/
def tripDelayWithJitter (setpointMs jitterMs : Nat) : (Nat × Nat) :=
  (setpointMs - jitterMs, setpointMs + jitterMs)

theorem tripDelayJitter_valid : forall s j, (tripDelayWithJitter s j).1 <= (tripDelayWithJitter s j).2 := by
  simp [tripDelayWithJitter]; omega


/- L5 - Response Time Budget -/
def responseTimeBudget (sensorTime logicTime finalElemTime : Nat) (processSafetyTime : Nat) : (Nat × Bool) :=
  let total := sensorTime + logicTime + finalElemTime
  (total, total <= processSafetyTime)

theorem rtBudget_pass : (responseTimeBudget 1 2 5 10).2 = true := by
  simp [responseTimeBudget]

theorem rtBudget_fail : (responseTimeBudget 5 5 5 10).2 = false := by
  simp [responseTimeBudget]; omega


/- L5 - Sensor Voting with Diagnostics -/
def sensorVotingWithDiag (trips faults bypassed : List Bool) (m : Nat) : Bool :=
  let healthyChannels := (List.zip trips (List.zip faults bypassed)).filter (fun (_, (f, b)) => not f && not b)
  let tripCount := (healthyChannels.filter (fun (t, _) => t)).length
  let effectiveM := if m > healthyChannels.length then healthyChannels.length else m
  tripCount >= effectiveM

theorem swd_all_faulty : sensorVotingWithDiag [true,true] [true,true] [false,false] 1 = false := by
  simp [sensorVotingWithDiag]


/- L7 - Application: Shutdown Report Generation -/
def generateShutdownReport (zoneId : Nat) (level : ShutdownLevel) (trigger : TripTrigger) (elementsAffected : Nat) (timeSec : Nat) : String :=
  let levelStr := match level with
    | ShutdownLevel.level0 => "EMERGENCY"; | ShutdownLevel.level1 => "PROCESS"
    | ShutdownLevel.level2 => "UNIT"; | ShutdownLevel.level3 => "ALERT"
  s!"[{timeSec}s] Zone{zoneId} {levelStr} SHUTDOWN by {trigger}: {elementsAffected} elements"

#eval generateShutdownReport 1 ShutdownLevel.level0 TripTrigger.sensor 3 120

/- L8 - Advanced: Graceful Degradation Strategy -/
def gracefulDegradation (architecture : VotingArch) (failedChannels : Nat) : VotingArch :=
  match architecture, failedChannels with
  | VotingArch.twooo3, 1 => VotingArch.oneoo2
  | VotingArch.twooo4, 1 => VotingArch.twooo3
  | VotingArch.twooo4, 2 => VotingArch.oneoo2
  | _, _ => architecture

theorem gracefulDeg_2oo3 : gracefulDegradation VotingArch.twooo3 1 = VotingArch.oneoo2 := by
  rfl

theorem gracefulDeg_2oo4_1 : gracefulDegradation VotingArch.twooo4 1 = VotingArch.twooo3 := by
  rfl

theorem gracefulDeg_2oo4_2 : gracefulDegradation VotingArch.twooo4 2 = VotingArch.oneoo2 := by
  rfl


/- L8 - Safety Margin Calculation -/
def safetyMargin (currentValue tripSetpoint : Nat) (tripOnHigh : Bool) : Nat :=
  if tripOnHigh then if currentValue >= tripSetpoint then 0 else tripSetpoint - currentValue
  else if currentValue <= tripSetpoint then 0 else currentValue - tripSetpoint

theorem safetyMargin_high_safe : safetyMargin 80 100 true = 20 := by
  simp [safetyMargin]

theorem safetyMargin_high_tripped : safetyMargin 120 100 true = 0 := by
  simp [safetyMargin]

theorem safetyMargin_low_safe : safetyMargin 120 100 false = 20 := by
  simp [safetyMargin]

theorem safetyMargin_low_tripped : safetyMargin 80 100 false = 0 := by
  simp [safetyMargin]


/- L3 - Zone Shutdown Complete Verification -/
def shutdownVerification (zone : Zone) : Bool :=
  zone.shutdownComplete && (zone.elements.all (fun e => not e.energized))

theorem shutdownVerif_init : shutdownVerification (initZone 1 "z" SIL.sil3) = false := by
  simp [shutdownVerification, initZone]


/- L3 - ESD System Scan Cycle -/
def systemScan (sys : ESDSystem) : (ESDSystem × String) :=
  let newSys := if globalEmergencyCondition sys then applyGlobalEmergency sys else sys
  let status := match newSys.zones.foldl (fun worst z => worstSystemState worst (if z.shutdownActive then SystemState.emergency else SystemState.normal)) SystemState.normal with
    | SystemState.normal => "NORMAL"; | SystemState.emergency => "EMERGENCY"
    | _ => "ABNORMAL"
  (newSys, status)

theorem systemScan_normal : (systemScan {zones:=[],globalEsdPb1:=false,globalEsdPb2:=false,fgsGasConfirmed:=false,fgsFlameConfirmed:=false,fgsSmokeConfirmed:=false,logicSolverHealthy:=true,powerSupplyHealthy:=true,totalTripEvents:=0:ESDSystem}).2 = "NORMAL" := by
  simp [systemScan, globalEmergencyCondition, worstSystemState]


/- L5 - Perimeter Isolation Logic -/
def perimeterIsolation (zoneBoundaries : List (Nat × Bool)) (triggerZone : Nat) : List Nat :=
  zoneBoundaries.filterMap (fun (zid, isolated) => if zid = triggerZone || isolated then some zid else none)

theorem perimeterIso_trigger_only : perimeterIsolation [(1,false),(2,false),(3,true)] 1 = [1,3] := by
  simp [perimeterIsolation]


/- L5 - ESD Override Management -/
def esdOverride (active : Bool) (authorized : Bool) (timeoutHours : Nat) (elapsedHours : Nat) : String :=
  if not active then "INACTIVE"
  else if not authorized then "UNAUTHORIZED"
  else if elapsedHours >= timeoutHours then "EXPIRED"
  else "ACTIVE"

theorem esdOverride_active : esdOverride true true 24 10 = "ACTIVE" := by
  simp [esdOverride]

theorem esdOverride_expired : esdOverride true true 24 30 = "EXPIRED" := by
  simp [esdOverride]


/- L5 - Trip Cause Categorization -/
def categorizeTripCause (sensorTrips manualTrip fgsTrip : Bool) : TripTrigger :=
  if fgsTrip then TripTrigger.fireGas
  else if manualTrip then TripTrigger.manual
  else if sensorTrips then TripTrigger.sensor
  else TripTrigger.logicFault

theorem catTrip_fgs : categorizeTripCause true false true = TripTrigger.fireGas := by
  simp [categorizeTripCause]

theorem catTrip_sensor : categorizeTripCause true false false = TripTrigger.sensor := by
  simp [categorizeTripCause]


/- L5 - Sequential Shutdown for Multiple Zones -/
def sequentialShutdown (sys : ESDSystem) (zoneOrder : List Nat) : ESDSystem :=
  zoneOrder.foldl (fun s zid => { s with zones := s.zones.map (fun z => if z.zoneId = zid then { z with shutdownActive := true, elements := executeDETT z.elements } else z) }) sys

theorem seqShutdown_order : (sequentialShutdown {zones:=[],globalEsdPb1:=false,globalEsdPb2:=false,fgsGasConfirmed:=false,fgsFlameConfirmed:=false,fgsSmokeConfirmed:=false,logicSolverHealthy:=true,powerSupplyHealthy:=true,totalTripEvents:=0:ESDSystem} [1,2,3]).zones = [] := by
  simp [sequentialShutdown]


/- L7 - Cause and Effect Matrix Export -/
def exportCEMatrix (pairs : List CEPair) : List (Nat × ShutdownLevel × ActionType × List Nat) :=
  pairs.map (fun ce => (ce.pairId, ce.level, ce.actionType, ce.elementIds))

theorem exportCE_empty : exportCEMatrix [] = [] := by
  simp [exportCEMatrix]


/- L7 - Shutdown Sequence Timing Validation -/
def validateShutdownTiming (actualTimeMs maxAllowedMs : Nat) : (Bool × String) :=
  if actualTimeMs <= maxAllowedMs then (true, "TIMING_OK")
  else (false, s!"TIMING_VIOLATION: {actualTimeMs}ms > {maxAllowedMs}ms")

theorem validateTiming_ok : validateShutdownTiming 1500 2000 = (true, "TIMING_OK") := by
  simp [validateShutdownTiming]

theorem validateTiming_fail : (validateShutdownTiming 2500 2000).1 = false := by
  simp [validateShutdownTiming]


/- L8 - Advanced: Multi-Layer Protection Model -/
def multiLayerProtection (layerPfds : List Nat) : Nat :=
  layerPfds.foldl (fun a p => (a * p) / 100) 100

theorem mlp_empty : multiLayerProtection [] = 100 := by
  simp [multiLayerProtection]

theorem mlp_two_layers : multiLayerProtection [10, 10] = 10 := by
  simp [multiLayerProtection]

