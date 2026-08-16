import requests
import json


observation = get_nmmo_observation(agent)

prompt = f"""
You are a strategic advisor for an NMMO3 reinforcement-learning agent.

Analyze the following structured observation:

{json.dumps(observation)}

Provide ONE concise strategy for the next few steps.

Return only:

GOAL:
PRIORITY:
ACTION:
"""

response = requests.post(
    "http://127.0.0.1:11434/api/generate",
    json={
        "model": "qwen3",
        "prompt": prompt,
        "stream": False
    }
)

result = response.json()

print("\n===== NMMO3 OBSERVATION =====")
print(json.dumps(observation, indent=2))

print("\n===== LLM STRATEGY =====")
print(result["response"])
