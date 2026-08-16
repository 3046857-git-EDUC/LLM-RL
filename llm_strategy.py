#!/usr/bin/env python3
"""
LLM-based strategy decision for NMMO3 agents via Ollama/Qwen3.

Usage:
    python llm_strategy.py < strategy_context.txt
"""

import json
import sys
import requests
import subprocess

OLLAMA_URL = "http://127.0.0.1:11434/api/generate"
MODEL = "qwen3"

# Map strategy directives to NMMO3 action codes
ACTION_MAP = {
    "MOVE_UP": 1,
    "MOVE_DOWN": 0,
    "MOVE_LEFT": 3,
    "MOVE_RIGHT": 2,
    "ATTACK": 5,
    "NOOP": 4,
    "USE_ITEM_1": 8,
    "USE_ITEM_2": 9,
    "USE_ITEM_3": 10,
    "USE_ITEM_4": 11,
    "USE_ITEM_5": 12,
    "BUY": 20,
    "SELL": 21,
}


def query_qwen3(strategy_context):
    """
    Query Qwen3 via Ollama for tactical strategy.
    
    Args:
        strategy_context (str): Full NMMO3 strategy context from C code
    
    Returns:
        dict: Parsed response with GOAL, PRIORITY, ACTION
    """
    
    prompt = f"""You are the strategic advisor for an NMMO3 reinforcement-learning agent.

The following information was generated directly from the current NMMO3 environment state.

Do not invent information. Do not explain reasoning. Be extremely brief.

Choose ONE immediate action that maximizes survival and useful progress.

{strategy_context}

Return EXACTLY this format (no markdown, no extra text):

GOAL: <goal>
PRIORITY: <priority>  
ACTION: <action>"""

    try:
        response = requests.post(
            OLLAMA_URL,
            json={
                "model": MODEL,
                "prompt": prompt,
                "stream": False,
                "temperature": 0.3,  # Low temp for deterministic strategy
            },
            timeout=10
        )
        response.raise_for_status()
        
        result = response.json()
        response_text = result.get("response", "").strip()
        
        return parse_strategy_response(response_text)
    
    except requests.exceptions.RequestException as e:
        print(f"Error querying Ollama: {e}", file=sys.stderr)
        return {
            "goal": "SURVIVE",
            "priority": "EXPLORE",
            "action": "NOOP",
            "action_code": ACTION_MAP["NOOP"],
            "error": str(e)
        }


def parse_strategy_response(response_text):
    """
    Parse Qwen3 response into structured strategy.
    
    Expected format:
        GOAL: <goal>
        PRIORITY: <priority>
        ACTION: <action>
    
    Args:
        response_text (str): Raw response from Qwen3
    
    Returns:
        dict: Parsed strategy with action_code
    """
    
    lines = response_text.split('\n')
    parsed = {
        "goal": "",
        "priority": "",
        "action": "",
        "action_code": ACTION_MAP["NOOP"],
        "raw_response": response_text
    }
    
    for line in lines:
        line = line.strip()
        if line.startswith("GOAL:"):
            parsed["goal"] = line.replace("GOAL:", "").strip()
        elif line.startswith("PRIORITY:"):
            parsed["priority"] = line.replace("PRIORITY:", "").strip()
        elif line.startswith("ACTION:"):
            action_str = line.replace("ACTION:", "").strip().upper()
            parsed["action"] = action_str
            
            # Map action string to NMMO3 action code
            if action_str in ACTION_MAP:
                parsed["action_code"] = ACTION_MAP[action_str]
            else:
                # Fallback: try to find partial match
                for key, code in ACTION_MAP.items():
                    if key in action_str:
                        parsed["action_code"] = code
                        break
    
    return parsed


def main():
    """Read strategy context from stdin and query Qwen3."""
    
    # Read full context from stdin
    strategy_context = sys.stdin.read().strip()
    
    if not strategy_context:
        print("Error: No strategy context provided", file=sys.stderr)
        sys.exit(1)
    
    # Query Qwen3
    strategy = query_qwen3(strategy_context)
    
    # Output as JSON for C to parse
    print(json.dumps(strategy))


if __name__ == "__main__":
    main()
