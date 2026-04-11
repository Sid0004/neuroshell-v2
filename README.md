
<!-- <img width="824" height="159" alt="image" src="https://github.com/user-attachments/assets/69609f23-c476-4c1c-a4b7-5f4d7b29e8f8" /> -->
<!-- <img width="1411" height="248" alt="image" src="https://github.com/user-attachments/assets/988f8c7a-f5be-47ef-a4c6-e7117b9318d6" />
# NeuroShell -->

  
    ███╗   ██╗ ███████╗ ██╗   ██╗ ██████╗   ██████╗  ███████╗ ██╗  ██╗ ███████╗ ██╗      ██╗     
    ████╗  ██║ ██╔════╝ ██║   ██║ ██╔══██╗ ██╔═══██╗ ██╔════╝ ██║  ██║ ██╔════╝ ██║      ██║     
    ██╔██╗ ██║ █████╗   ██║   ██║ ██████╔╝ ██║   ██║ ███████╗ ███████║ █████╗   ██║      ██║     
    ██║╚██╗██║ ██╔══╝   ██║   ██║ ██╔══██╗ ██║   ██║ ╚════██║ ██╔══██║ ██╔══╝   ██║      ██║     
    ██║ ╚████║ ███████╗ ╚██████╔╝ ██║  ██║ ╚██████╔╝ ███████║ ██║  ██║ ███████╗ ███████╗ ███████╗
    ╚═╝  ╚═══╝ ╚══════╝  ╚═════╝  ╚═╝  ╚═╝  ╚═════╝  ╚══════╝ ╚═╝  ╚═╝ ╚══════╝ ╚══════╝ ╚══════╝
       
        

**A Modern, GPU-Rendered Terminal with AI-Powered Command Translation**

![License](https://img.shields.io/badge/license-MIT-blue.svg)
![C++](https://img.shields.io/badge/C++-17-blue.svg)
![Platform](https://img.shields.io/badge/platform-Windows-blue.svg)

---

NeuroShell is a Windows-native AI terminal that combines a real command shell with agent-style workflow features: deterministic actions, policy guardrails, task planning, step-wise execution, and tabbed session UX.

This project is designed to go beyond a basic "AI wrapper" by adding product-level control, safety, and repeatable execution.

## 1. Project Summary

### Problem
Traditional terminals are powerful but not beginner-friendly. Pure AI command wrappers are easier to use, but often unsafe, unpredictable, and hard to trust for real development workflows.

### Solution
NeuroShell provides:
- Simple local intent translation for common commands
- Local model fallback for high-volume requests
- Natural language to command translation (Groq + Gemini cloud fallback)
- Deterministic built-in actions for reliability
- Safety policy engine with risk scoring and blocking
- Multi-step task planning and guided execution
- Tabbed UI and timestamped command history panel

### Outcome
Users can execute shell workflows faster with safety checks, while still retaining full command-line flexibility.

## 2. Key Differentiators (Why this is not just an AI wrapper)

- Deterministic Intent Engine:
  Common intents like `build project`, `run tests`, and `run app` bypass AI and map to fixed commands.
- Policy Guardrails:
  Commands are classified into `LOW`, `MEDIUM`, `HIGH`, `CRITICAL` risk with mode-based enforcement.
- Task Engine:
  Supports multi-step plans with step confirmations, auto mode for safe steps, status tracking, and cancellation.
- UX for Control:
  Tabs, side history panel with timestamps, and per-command confirmation flow.
- Model Routing Control:
  `/model` command to force model selection or use auto fallback.

## 3. Feature Set

### Core Terminal
- Execute normal Windows commands
- Stateful `cd` handling
- Output + exit-code aware status messaging

### AI Features
- Natural language query routing
- AI command suggestion with explanation
- Confirmation before execution
- Model selection:
  - `local` (Ollama / localhost:11434)
  - `groq-llama-3.1-8b-instant`
  - `groq-llama-3.3-70b-versatile`
  - `gemini-2.5-flash`
  - `gemini-2.0-flash`
  - `gemini-1.5-flash`

### Safety and Policy
- Policy modes:
  - `off`
  - `balanced`
  - `strict`
- Block/require confirmation based on risk
- Exact `YES` required for higher-risk cases

### Task Engine
- `/task [goal]` to create plan
- `/task run` for step-by-step mode
- `/task auto` for low-risk autopilot mode
- `/task status` to inspect progress
- `/task cancel` to stop active plan

### Interface
- Black-themed Win32 terminal UI
- Multi-tab support (`+ New Tab`)
- Right-side history panel with:
  - Date/Time
  - Tab
  - Mode
  - Command

## 4. Command Reference

### App Commands
- `/key gemini <GEMINI_API_KEY>`
- `/key groq <GROQ_API_KEY>`
- `/key show`
- `/model` or `/model <name|auto>`
- `/policy` or `/policy <strict|balanced|off>`
- `/task <goal>`
- `/task run`
- `/task auto`
- `/task status`
- `/task cancel`
- `/history`
- `/help`
- `/clear`
- `/exit`

Note: Slash is optional for app commands in many cases (example: `model`, `task build`).

### API Key Setup (Clone-Friendly)

After cloning, create `neuroshell.keys.json` in the project root (same folder as `README.md`) and paste keys:

```json
{
  "groq_api_key": "YOUR_GROQ_KEY",
  "gemini_api_key": "YOUR_GEMINI_KEY"
}
```

- A template file is included: `neuroshell.keys.example.json`
- `neuroshell.keys.json` is ignored by git, so secrets are never committed
- You can also set keys inside app using `/key groq ...` and `/key gemini ...`

## 5. Architecture

```text
+-------------------+       +----------------------+       +--------------------+
|   Win32 GUI       | ----> | Command Router       | ----> | Shell Executor     |
| (tabs, history)   |       | (built-in/AI/task)   |       | (cmd process, I/O) |
+-------------------+       +----------------------+       +--------------------+
           |                          |                                |
           |                          v                                v
           |                 +----------------+               +------------------+
           |                 | Safety Policy  |               | Task Engine      |
           |                 | (risk gating)  |               | (multi-step plan)|
           |                 +----------------+               +------------------+
           |                          |
           |                          v
           |                 +----------------+
           +---------------> | AI Client      |
                             | (local rules + |
                             |  local model + |
                             |  Gemini API)   |
                             +----------------+
```

## 6. Tech Stack

- Language: C++17
- Build System: CMake
- UI: Win32 API + RichEdit + Common Controls
- HTTP: WinHTTP
- JSON: nlohmann/json
- Formatting: fmt
- Target OS: Windows

## 7. Build and Run

## Prerequisites
- Windows 10/11
- CMake 3.14+
- MSVC Build Tools / Visual Studio C++ toolchain

## Build
```powershell
cmake -S . -B build
cmake --build build --config Release
```

## Run
```powershell
.\build\Release\neuroshell.exe
```

Minimal setup for a new clone:
1. Copy `neuroshell.keys.example.json` to `neuroshell.keys.json`
2. Add at least one key (Groq recommended for high request volume)
3. Build and run

## 8. Suggested Demo Script (for PPT/live demo)

1. Launch app and show tabs/history panel.
2. Run normal shell command: `dir`.
3. Show deterministic intent:
   - `task build` (or `/task build`)
4. Show policy control:
   - `/policy strict`
   - Try a risky command and show safety behavior.
5. Show task workflow:
   - `/task health check`
   - `/task run` or `/task auto`
6. Show model control:
   - `/model`
   - `/model gemini-2.0-flash`

## 9. Report/PPT Ready Sections

### Title
NeuroShell: A Policy-Aware AI Terminal with Deterministic Task Execution

### Abstract (short)
NeuroShell is a Windows-native intelligent terminal that integrates natural language command generation with deterministic execution paths, policy-based safety controls, and step-wise task automation. Unlike basic AI wrappers, NeuroShell introduces structured workflow execution, risk-aware command gating, and tabbed operational UX to improve reliability, trust, and practical usability.

### Problem Statement
How can we improve terminal usability with AI without sacrificing safety, predictability, and workflow control?

### Objectives
- Reduce command-line complexity for users
- Keep critical actions safe and auditable
- Provide deterministic execution for high-frequency dev tasks
- Support multi-step workflows with status visibility

### Novel Contributions
- Hybrid intent resolution (deterministic + AI)
- Runtime policy modes for command risk handling
- Task engine with run/auto/status/cancel lifecycle
- Timestamped command telemetry in integrated history panel

### Results (qualitative)
- Improved UX for beginners and fast operators
- Better safety posture than plain AI translators
- Better reproducibility via deterministic and task-based flows

## 10. Limitations

- Depends on external API quota for AI paths
- Policy engine currently rule-based (not context-learning)
- Task plans are deterministic templates (not yet adaptive)
- Per-tab working directory isolation is not fully separated

## 11. Future Work

- Task report export (`/task export`) for audits and presentations
- Git-native change plans (preview diff -> apply -> build/test)
- Policy profiles per workspace/project
- Retrieval-augmented workspace understanding

---

## 12. Presentation Q&A Prep — Tough Questions & Honest Answers

> Use this section to prepare for questions the judges/evaluators will likely ask.

---

### Q1: "What AI or ML model are you using? Did you train it yourself?"

**Answer:**
We use a hybrid approach. For common commands, we use a **local simple AI intent layer** that maps phrases like “build the project” or “run tests” to fixed commands. When the request is outside those patterns, we fall back to Google's **Gemini API** (specifically gemini-2.5-flash, gemini-2.0-flash, and gemini-1.5-flash as fallback). We did **not** train a model from scratch.

What **we built** is the entire system around it:
- The command pipeline and routing logic
- The safety/policy engine (fully custom, rule-based, written in C++)
- The task planning engine (deterministic templates, not AI)
- The Win32 GUI with tabs and history panel
- The HTTP layer (WinHTTP) for calling the API

**Key point to make:** "We deliberately separated the AI module so that any model — Gemini, OpenAI, or a local model — can be swapped in. The intelligence of the *system* is in the safety, routing, and task layers we built, not just the LLM."

---

### Q2: "What is tokenization? Does your app do any tokenization?"

**Answer:**
Tokenization is the process by which language models split input text into smaller units called **tokens** (words, subwords, or characters) before processing. For example:
- "build the project" → `["build", "the", "project"]` (LLM perspective: broken into sub-word tokens by the model's tokenizer like BPE or SentencePiece)

**In our app:** We do **not** implement tokenization ourselves. Tokenization happens internally inside Gemini's infrastructure before it processes our prompt. We send a plain text prompt via the REST API and receive a plain text response.

However, we are **aware** of token limits — Gemini Flash models support large context windows (1M tokens for 1.5-flash), which is why they are suitable for shell workflows where command history could be long.

---

### Q3: "How does the natural language to command translation work?"

**Answer:**
1. The user types a natural language query (e.g., "list all files modified today").
2. We first check our **simple local intent engine** — if it's a known high-frequency task (build, run, test), we map it to a fixed command without calling the API.
3. If it's not a known intent, we send a **structured prompt** to the Gemini API via HTTPS/JSON (using WinHTTP).
4. The prompt instructs Gemini to return only a valid Windows shell command and a short explanation, in JSON format.
5. We parse the JSON response, sanitize the command (strip markdown fences, etc.), and present it to the user for confirmation.

---

### Q4: "Is this just a ChatGPT/Gemini wrapper? What's original about it?"

**Answer:**
A plain wrapper would be: user types → send to API → print response. That's it.

NeuroShell adds:
| Feature | Plain Wrapper | NeuroShell |
|---|---|---|
| Safety gating | ❌ | ✅ 4-level risk engine |
| Deterministic intents | ❌ | ✅ Bypasses AI for speed/reliability |
| Multi-step task plans | ❌ | ✅ `/task` engine with lifecycle |
| Confirmation flows | ❌ | ✅ Requires exact YES for critical cmds |
| Model fallback routing | ❌ | ✅ Auto fallback chain |
| Command history + tabs | ❌ | ✅ Full Win32 UX |

**The core thesis is:** AI should be one component in a reliable system, not the entire system.

---

### Q5: "How does your safety policy work? Is it ML-based?"

**Answer:**
Our safety policy is **rule-based**, not ML-based. This is intentional. We use keyword pattern matching to classify commands into four risk levels:

- **LOW** — safe read-only or informational commands
- **MEDIUM** — file modifications, process kills, service stops
- **HIGH** — recursive deletes, hard git resets
- **CRITICAL** — format, diskpart, shutdown, registry deletion (blocked or require exact "YES")

We chose rule-based because:
1. It is 100% deterministic — no false negatives on dangerous patterns
2. It adds no latency
3. It works offline, no model dependency for safety

Policy is also configurable: `strict`, `balanced`, or `off` modes change how aggressively confirmations are required.

---

### Q6: "What happens if the Gemini API is down or your quota runs out?"

**Answer:**
We have a **model fallback chain**: gemini-2.5-flash → gemini-2.0-flash → gemini-1.5-flash. If a model returns a quota/rate-limit error (HTTP 429), the client automatically retries with the next model.

We also handle this at the UX level — error messages tell the user exactly what happened (quota reached, bad API key, model unavailable) with clear text rather than crashing or showing a raw HTTP error.

For the deterministic intent paths (build, test, run), the app **works entirely without the API**.

---

### Q7: "Why not use a local/offline model like Llama or Phi?"

**Answer:**
We already support a local backend first, using an Ollama-style server on `localhost:11434` for high-volume requests. The `AIClient` class is still swappable, so if we want to change the local model family later, we only need to update that module.

We still keep Gemini as the cloud fallback because:
- It is useful when the local model is not installed or not running
- It gives us a backup path if the local server is unavailable
- It lets the app keep working even when one backend fails

For the highest request volume with no API quota pressure, the local backend is the preferred path.

---

### Q8: "What is a large language model? How does it understand natural language?"

**Answer (short version for judges):**
An LLM is a neural network (transformer architecture) trained on massive text datasets to predict the next token given prior context. Through this training, it learns grammar, coding syntax, command patterns, and intent.

When we send "list files modified today" as a prompt, Gemini uses its learned representation to associate that intent with the Windows command `forfiles /D 0 /C "cmd /c echo @file"` or similar — it has seen millions of examples of natural language descriptions paired with code/commands during pre-training.

We leverage this capability via API rather than reinventing it.

---

### Q9: "How do you prevent prompt injection or malicious inputs?"

**Answer:**
We have multiple layers:
1. **Prompt structure** — Our prompt explicitly instructs Gemini to only output a shell command and explanation in JSON. Free-form text injection is harder to exploit.
2. **Output sanitization** — We strip markdown code fences, "command:" prefixes, and whitespace from the returned command before presenting it.
3. **Safety policy** — Even if a malicious command is returned by the model, it must pass our risk evaluation. High/Critical risk commands are blocked or require explicit confirmation.
4. **Confirmation gate** — The user always sees the command before it runs. Nothing executes without user approval.

---

### Q10: "What's the difference between gemini-2.5-flash and gemini-1.5-flash?"

**Answer:**
Both are lightweight (flash tier) variants optimized for speed over depth.
- **2.5-flash** — Newer, better reasoning, faster, preferred default
- **2.0-flash** — Stable middle tier, good fallback
- **1.5-flash** — Older but extremely reliable, final fallback; supports 1M token context window

All three are part of Google's Gemini family and accessible via the same API endpoint structure. We use them in priority order with automatic fallback.

---

### Q11: "What dataset did you use to train your model?"

**Answer:**
We did **not** train a model, so we have no training dataset. Gemini was pre-trained by Google on a massive, proprietary corpus of internet text, books, and code — we have no visibility into the exact dataset.

However, if asked "what data does your system use" — the answer is:
- **Input at runtime:** The user's natural language query + a fixed system prompt we write
- **Prompt design:** We instruct the model to act as a Windows shell assistant and return JSON only
- **No fine-tuning, no dataset:** We use the base model as-is via REST API

**Deflect gracefully:** "Since we leverage a pre-trained LLM via API, our contribution is not in the training data or model architecture — it's in the application layer: routing, safety, and task planning."

---

### Q12: "What activation function does your model use?"

**Answer:**
Since we did not train or build a model, we do not control the activation functions. These are internal to Gemini's architecture.

But you should know this for general context:
- Modern LLMs like Gemini use the **transformer architecture**
- In transformers, the feed-forward layers typically use **GELU (Gaussian Error Linear Unit)** or **SwiGLU** as activation functions — these are smoother than ReLU and perform better in deep networks
- The attention mechanism itself uses **Softmax** to compute attention weights over tokens
- Older models used **ReLU**; newer ones use **GELU/SwiGLU** for better gradient flow

**Honest line to give:** "The activation functions are internal to Gemini's transformer layers — likely GELU or SwiGLU, standard for modern LLMs. Our project works at the API level above the model's internals."

---

### Q13: "What is tagging / POS tagging / NER? Does your app do it?"

**Answer:**
**Tagging** in NLP refers to labeling tokens in a sentence with categories:
- **POS tagging (Part-of-Speech):** Labels words as noun, verb, adjective, etc. E.g., `"delete the file"` → `delete=VERB, the=DET, file=NOUN`
- **NER (Named Entity Recognition):** Identifies entities like names, dates, locations. E.g., `"launch app on Friday"` → `app=PRODUCT, Friday=DATE`
- **Intent tagging:** Classifying the whole input into a category (e.g., `"build project"` → intent=BUILD)

**In our app:**
- We do **not** explicitly implement POS/NER tagging
- However, our **deterministic intent engine** is effectively a form of **rule-based intent classification** — we scan the input for keyword tokens (`build`, `run`, `test`) and classify its intent
- Full NLP tagging is handled implicitly by Gemini's internal processing of our prompt

---

### Q14: "What is an embedding? What is a vector database?"

**Answer:**
An **embedding** is a numerical vector (list of floating point numbers) that represents the semantic meaning of text. Similar meanings are closer together in vector space.

A **vector database** stores these embeddings and allows fast similarity search — used in RAG (Retrieval-Augmented Generation) systems.

**In our app:** We do not use embeddings or a vector database. Gemini processes our prompt directly without retrieval. In future work, we could add RAG to let the user query their codebase semantically before generating commands.

---

### Q15: "What is the difference between supervised, unsupervised, and reinforcement learning?"

**Answer (brief, so you sound prepared):**
- **Supervised learning:** Trained on labeled input-output pairs. E.g., training a model on (command description, shell command) pairs.
- **Unsupervised learning:** Finds patterns in data with no labels. E.g., clustering similar commands.
- **Reinforcement learning:** Agent learns by trial and feedback (reward/penalty). E.g., RLHF (Reinforcement Learning from Human Feedback) used to align Gemini/GPT to be helpful.

**For Gemini specifically:** It was trained using:
1. Pre-training on text (self-supervised/next-token prediction)
2. Instruction fine-tuning (supervised)
3. RLHF to align responses with human preferences

**Our app:** None. We consume the final model via API.

---

### Q16: "What is overfitting? How do you prevent it?"

**Answer:**
**Overfitting** is when a model memorizes training data too well and fails to generalize to new inputs.

Prevention methods: Dropout, regularization (L1/L2), more training data, early stopping, cross-validation.

**For our project:** Since we use a pre-trained API model and built no ML pipeline, overfitting is not a concern for us. However, this question shows knowledge, so you can mention: "Our safety policy uses explicit rules specifically to avoid the unpredictability that comes when ML models encounter edge cases — rule-based logic doesn't overfit."

---

### Q17: "What is fine-tuning? Did you fine-tune Gemini?"

**Answer:**
Fine-tuning is the process of taking a pre-trained model and training it further on a smaller task-specific dataset to specialize its behavior.

**We did not fine-tune Gemini.** Fine-tuning requires:
- A labeled dataset of (input, ideal output) pairs
- Access to model weights or a fine-tuning API
- Significant compute and time

Instead, we use **prompt engineering** — carefully writing the system prompt to steer Gemini's behavior at inference time. This is called **in-context learning** and is faster and cheaper than fine-tuning for many applications.

---

### Q18: "What is a transformer? What is attention?"

**Answer (short version):**
A **transformer** is the neural network architecture used by all modern LLMs (GPT, Gemini, etc.), introduced in the "Attention Is All You Need" paper (2017).

**Self-attention** is its key mechanism: for each token, the model computes how much to "attend to" every other token in the context window. This lets it capture long-range dependencies in text.

$$\text{Attention}(Q, K, V) = \text{Softmax}\left(\frac{QK^T}{\sqrt{d_k}}\right)V$$

Where Q = Query, K = Key, V = Value matrices derived from token embeddings.

**For our project:** The transformer architecture is what enables Gemini to understand "list files changed today" and output `forfiles /D 0`. We use it as a black box via API.

---

### One-line answers for rapid-fire questions

| Question | Short Answer |
|---|---|
| Did you train a model? | No, we use Gemini API |
| What language? | C++17 |
| What is tokenization? | Breaking text into tokens before LLM processing; Gemini handles it internally |
| Is the safety engine AI? | No, it's deterministic rule-based (by design) |
| Can it work offline? | Yes, for deterministic intents (build/test/run) |
| Why C++? | Native Win32, no runtime dependencies, full OS access |
| What's the UI framework? | Win32 API with RichEdit controls, no external GUI lib |
| Why not Python? | Performance, native terminal integration, no interpreter dependency |
| What dataset? | None — Gemini is pre-trained by Google, we use it via API |
| What activation function? | Internal to Gemini — likely GELU/SwiGLU in feed-forward layers |
| Do you use tagging? | Rule-based intent classification; full NLP tagging done inside Gemini |
| Did you fine-tune? | No — we use prompt engineering (in-context learning) |
| What is overfitting? | Memorizing training data; not applicable since we train no model |
| What is RLHF? | Reinforcement Learning from Human Feedback — how Gemini was aligned |
| What is an embedding? | Numerical vector for semantic meaning; we don't use them directly |
| What is attention? | Mechanism scoring how much each token relates to others in context |

## 12. Project Status

- Current stable checkpoint tag: `checkpoint-ui-v1`
- Checkpoint commit: `d02b8df`

(Use this as rollback baseline if needed.)
