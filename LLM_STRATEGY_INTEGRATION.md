# NMMO3 + Qwen3 LLM Strategy Integration

## Architecture

This integrates **Qwen3 LLM decision-making** with the NMMO3 C environment.

```
┌─────────────────────────────────────────────────────────────────┐
│ NMMO3 C Environment (nmmo3.c)                                   │
├─────────────────────────────────────────────────────────────────┤
│                                                                 │
│  Every 36 frames (decision step):                              │
│    1. get_strategy_context(&env, pid)                          │
│       → extracts: position, HP, enemies, items, progression    │
│       → returns StrategyContext with serialized .text field    │
│                                                                 │
│    2. query_llm_strategy(context)                              │
│       → writes context to /tmp/nmmo3_strategy_context.txt      │
│       → calls: cat ... | python3 llm_strategy.py > response.json
│       → parses JSON response                                   │
│       → returns NMMO3 action code (0-25)                       │
│                                                                 │
│    3. env.actions[pid] = action_code                           │
│       → passed to c_step(&env)                                 │
│                                                                 │
│    4. c_render(&env) displays result                           │
│                                                                 │
└─────────────────────────────────────────────────────────────────┘
                            ↕ (temp files)
┌─────────────────────────────────────────────────────────────────┐
│ Python LLM Wrapper (llm_strategy.py)                            │
├─────────────────────────────────────────────────────────────────┤
│                                                                 │
│  Reads strategy context from stdin                             │
│  Calls: requests.post(http://127.0.0.1:11434/api/generate)    │
│  Model: qwen3                                                  │
│  Prompt: Strategic decision instruction + context             │
│  Response parsing:                                             │
│    GOAL: <goal>                                               │
│    PRIORITY: <priority>                                        │
│    ACTION: <action_name>                                       │
│  Maps ACTION to action_code via ACTION_MAP                    │
│  Outputs JSON: {"action_code": <int>, "goal": ..., ...}      │
│                                                                 │
└─────────────────────────────────────────────────────────────────┘
                            ↕ (HTTP)
┌─────────────────────────────────────────────────────────────────┐
│ Ollama Server (http://127.0.0.1:11434)                         │
├─────────────────────────────────────────────────────────────────┤
│  Model: qwen3                                                   │
│  Accepts: prompt (strategy context + decision instruction)    │
│  Returns: Short strategic response (GOAL/PRIORITY/ACTION)     │
└─────────────────────────────────────────────────────────────────┘
```

---

## Code Components

### 1. Strategy Context Generation (C)
**File:** `strategy_context.c`

```c
int build_strategy_context(MMO* env, int pid, StrategyContext* context)
```
- Extracts decision-relevant game state
- Filters to observation window (±7 cols, ±5 rows)
- Serializes to **16KB text buffer** with sections:
  - SELF (position, levels, HP, equipment, inventory)
  - NEARBY_PLAYERS (allies with relative positions)
  - NEARBY_ENEMIES (NPCs with stats & distance)
  - NEARBY_ITEMS (resources on ground)
  - PROGRESSION (cumulative rewards)
  - MARKET (buy/sell activity)

### 2. C Wrapper Functions (nmmo3.c)
```c
StrategyContext* get_strategy_context(MMO* env, int pid)
```
- Returns pointer to strategy context (no printing)
- Static allocation for efficiency

```c
int query_llm_strategy(StrategyContext* context)
```
- Writes context to temp file
- Calls Python script via shell
- Parses JSON response
- Returns NMMO3 action code (0-25)

### 3. Python LLM Interface (llm_strategy.py)
- Reads context from stdin
- Sends to Ollama via HTTP POST
- Model: `qwen3` (configurable)
- Temperature: 0.3 (deterministic)
- Parses response: `GOAL: ... PRIORITY: ... ACTION: ...`
- Maps ACTION string to NMMO3 action code via `ACTION_MAP`
- Outputs JSON with `action_code` field

### 4. Action Mapping
```python
ACTION_MAP = {
    "MOVE_UP": 1,
    "MOVE_DOWN": 0,
    "MOVE_LEFT": 3,
    "MOVE_RIGHT": 2,
    "ATTACK": 5,
    "NOOP": 4,
    "USE_ITEM_1": 8,
    ...
    "BUY": 20,
    "SELL": 21,
}
```

---

## Data Flow Example

**NMMO3 State:**
```
SELF
position=256,128
combat_level=12
hp=84/100
gold=37
equipment_attack=18
equipment_defense=15

NEARBY_ENEMIES count=2
enemy id=17 rel=(2,1) dist=3 combat=14 hp=90/100 ranged=0
enemy id=23 rel=(6,-2) dist=8 combat=8 hp=30/80 ranged=1

NEARBY_ITEMS count=1
item id=15 type=4 tier=3 rel=(1,0) dist=1
```

↓ (piped to Qwen3)

**Qwen3 Response:**
```
GOAL: SURVIVE
PRIORITY: AVOID_STRONGER_ENEMY
ACTION: MOVE_UP
```

↓ (parsed & mapped)

**C Action:**
```c
env.actions[0] = 1  // ATN_UP
```

↓ (executed)

**NMMO3 Step:**
- Agent moves up
- Avoids the stronger enemy (combat=14)
- Next decision step generates fresh context

---

## Setup & Usage

### Prerequisites
1. **Ollama installed** with Qwen3 model
   ```bash
   ollama pull qwen3
   ollama serve  # Runs on http://127.0.0.1:11434
   ```

2. **Python dependencies**
   ```bash
   pip install requests
   ```

### Running

**Option 1: Demo with LLM Strategy**
```bash
cd /home/oli/pufferlib
make clean && make
./build.sh
# In nmmo3.c demo(), Qwen3 strategy is already enabled
```

**Option 2: Test LLM Integration Standalone**
```bash
# Generate a sample context
cat /tmp/nmmo3_strategy_context.txt | python3 ocean/nmmo3/llm_strategy.py

# Or test the response parser
echo 'GOAL: SURVIVE
PRIORITY: EXPLORE
ACTION: MOVE_DOWN' | python3 -c "
import json, sys
...parse logic...
"
```

### Switching Between NN and LLM
In `nmmo3.c::demo()`:

```c
// Use neural network (fast)
forward(net, env.observations, env.terminals, env.actions);

// OR use Qwen3 (interpretable)
StrategyContext* context = get_strategy_context(&env, 0);
int llm_action = query_llm_strategy(context);
env.actions[0] = llm_action;
```

---

## Design Principles

✅ **Clear Abstraction Boundary**
- C handles: fast simulation, observation extraction
- Python handles: LLM interface, response parsing
- Separated concerns → easy to swap/debug

✅ **Deterministic Strategy**
- Low temperature (0.3) for reproducible decisions
- Fixed action mapping → no randomness in interpretation

✅ **Minimal Latency Impact**
- Context generation: ~1-2ms (C)
- LLM query: ~50-500ms (network bound)
- Decisions only every 36 frames → acceptable for exploration

✅ **Interpretable Decisions**
- Qwen3 output is human-readable
- Can log GOAL/PRIORITY for analysis
- No black-box neural network decisions

---

## Extending

### Add More Action Types
In `llm_strategy.py`:
```python
ACTION_MAP = {
    ...
    "MOVE_UP_FAST": 23,  # ATN_UP_SHIFT
    "EQUIP_ARMOR": 22,   # Custom mapping
}
```

### Customize Qwen3 Prompt
In `llm_strategy.py::query_qwen3()`:
```python
prompt = f"""
You are a tactical advisor for an NMMO3 agent.
Focus on: combat readiness, resource gathering, territory control.
...
"""
```

### Hybrid Strategy
Mix NN + LLM:
```c
// 80% of time: use fast neural network
if (env.tick % 5 != 0) {
    forward(net, env.observations, env.terminals, env.actions);
} else {
    // 20% of time: use interpretable LLM
    StrategyContext* context = get_strategy_context(&env, 0);
    env.actions[0] = query_llm_strategy(context);
}
```

---

## Troubleshooting

| Issue | Solution |
|-------|----------|
| `Connection refused` | Ensure `ollama serve` is running on port 11434 |
| `JSON parse error` | Check Qwen3 response format; may need prompt adjustment |
| `Temp file permission` | Ensure `/tmp` is writable (or change to another directory) |
| `Python not found` | Use full path in C code: `/usr/bin/python3` |
| `Slow decisions` | Increase temperature or reduce prompt length |

