# Re-architecting USSD Session Flow with Sapo DSL Engine

This document outlines the approach for replacing the complex, legacy manual state machine (`NaloUssdInteractionManager.cs`) with the standardized Sapo DSL Engine inside the `WssdApi` C++ project.

## Goal Description

We will transition the USSD flow execution logic to the new `sapo` DSL Engine while ensuring high concurrency and strict architectural boundaries. The C++ `UssdSessionService` will act as a highly concurrent orchestrator that leverages the precompiled Sapo Engine library.

### Key Requirements Addressed:
1. **Compiled Artifact**: We will link the precompiled `libsapo_core.a` static library into `WssdApi` rather than compiling the Sapo DSL source files directly within the project. This keeps the `WssdApi` lightweight and cleanly separated.
2. **High Concurrency with `drogon::Task`**: The orchestrator must handle millions of concurrent users seamlessly. We will wrap the Sapo VirtualMachine executions in `drogon::Task` coroutines to ensure non-blocking scalability.
3. **Redis State & Navigation Cursor**: The navigation state stored in Redis will explicitly track the user's current menu and selected option. On every request, the `RuntimeContext` will be hydrated from Redis, handed over to Sapo for execution, and upon suspension/completion, the newly mutated context will be synced back to Redis under the session ID.

## Proposed Changes

---

### Build Configuration

#### [MODIFY] [CMakeLists.txt](file:///Users/emmanueladdo-odame/Documents/cpp_kitchen/WssdApi/CMakeLists.txt)
- Remove any direct inclusion of Sapo source files (if present).
- Add the `sapo-engine/include` directory to `target_include_directories`.
- Link `WssdApi` against the precompiled `/Users/emmanueladdo-odame/Documents/cpp_kitchen/sapo-engine/build/libsapo_core.a`.

---

### UssdSessionService

#### [MODIFY] [UssdSessionService.h](file:///Users/emmanueladdo-odame/Documents/cpp_kitchen/WssdApi/domain_services/ussd_sessions/UssdSessionService.h)
- Inject the Redis client dependency (e.g., `drogon::nosql::RedisClientPtr`).
- Include the necessary Sapo headers (`<sapo/runtime/VirtualMachine.hpp>`, `<sapo/runtime/Context.hpp>`) and `NaloToSapoTranslator.hpp`.
- Ensure all handlers return `drogon::Task<...>` to support coroutines.

#### [MODIFY] [UssdSessionService.cc](file:///Users/emmanueladdo-odame/Documents/cpp_kitchen/WssdApi/domain_services/ussd_sessions/UssdSessionService.cc)
- **`handleNaloUssdSessionInteraction` Refactoring**:
    - **Initiation Phase** (`USERDATA` starts with `*`):
        - `co_await` the fetch of the USSD Service Flow from PostgreSQL using the USSD Code.
        - Call `NaloToSapoTranslator::Translate(ussdFlowArray)` to generate the Sapo blueprint.
        - Initialize a `sapo::runtime::RuntimeContext`, populating it with initial session data (`MSISDN`, `NETWORK`).
        - Execute `VirtualMachine::runBlueprint()` (wrapped appropriately to maintain coroutine thread safety if Sapo Engine performs blocking operations, though in-memory AST execution is typically fast enough to run synchronously inline).
        - Retrieve the generated prompt from the Context.
        - Initialize the navigation cursor (e.g., current menu ID) within the context.
        - `co_await` saving the serialized state (`context.serializeState()`) and the JSON blueprint to Redis using the `SESSIONID` as the key.
        - Return the prompt to the user.

    - **Continuation Phase**:
        - `co_await` the fetch of the saved serialized `RuntimeContext` and Sapo blueprint from Redis using the `SESSIONID`.
        - Instantiate the `RuntimeContext` and load the state (`context.deserializeState()`).
        - Read the current navigation cursor to determine where the user is.
        - Inject the user's new input (`USERDATA`) into the appropriate context variable.
        - Execute `VirtualMachine::resumeBlueprint()`.
        - Retrieve the new prompt and update the navigation cursor within the context.
        - `co_await` saving the updated context back to Redis.
        - Respond with the new prompt, or terminate if the session is complete.

## Verification Plan

### Automated Tests
- Ensure `libsapo_core.a` links correctly without undefined symbol errors during the `WssdApi` build process.

### Manual Verification
- Start a local instance of the application.
- Trigger a mock Nalo USSD webhook POST request for the initiation phase.
- Verify the system properly translates the flow, suspends, stores the cursor and state in Redis, and returns the correct prompt.
- Send a follow-up request to verify the `drogon::Task` properly pulls state from Redis, resumes execution, and syncs the new mutated state back.

---

## Mathematical Behavioural Model

Sapo Engine can be modelled as a **durable labelled transition system**. At execution step \(t\), define the complete workflow state as

\[
S_t = (W, n_t, C_t, K_t, \sigma_t)
\]

where \(W\) is the parsed workflow, \(n_t\) is the current node, \(C_t\) is the runtime context, \(K_t\) is the execution-control state (for example, loop frames and return positions), and \(\sigma_t\) is the session status. Given user input \(I_t\), an external event \(E_t\), and a capability result \(R_t\), the fundamental behavioural equation is

\[
\boxed{S_{t+1}, O_t = \delta_W(S_t, I_t, E_t, R_t)}
\]

Here, \(\delta_W\) is the transition function induced by the workflow and \(O_t\) is an observable prompt, result, or error. Expanded, this is

\[
\boxed{
(n_{t+1}, C_{t+1}, K_{t+1}, \sigma_{t+1}), O_t
= \delta_W(n_t, C_t, K_t, \sigma_t, I_t, E_t, R_t)
}
\]

### Solving a transition

A transition consists of dispatching a node, executing its task, updating context, and selecting the next node:

\[
\delta_W = P \circ U \circ X \circ D
\]

or, operationally,

\[
\begin{aligned}
T_t &= D(\operatorname{type}(n_t)) \\
R_t &= X(T_t, C_t, I_t, E_t) \\
C_{t+1} &= U(C_t, R_t) \\
n_{t+1} &= P(n_t, C_{t+1}, R_t) \\
\sigma_{t+1} &= Q(n_t, R_t)
\end{aligned}
\]

The transition is selected piecewise by node type:

\[
\delta_W(S_t)=
\begin{cases}
\delta_{action}(S_t), & \operatorname{type}(n_t)=action \\
\delta_{command}(S_t), & \operatorname{type}(n_t)=command \\
\delta_{choice}(S_t), & \operatorname{type}(n_t)=choice \\
\delta_{if}(S_t), & \operatorname{type}(n_t)=if \\
\delta_{transform}(S_t), & \operatorname{type}(n_t)=transform \\
\delta_{loop}(S_t), & \operatorname{type}(n_t)=loop \\
\delta_{wait}(S_t), & \operatorname{type}(n_t)=wait \\
\delta_{terminate}(S_t), & \operatorname{type}(n_t)=terminate \\
\delta_{error}(S_t), & \text{execution fails}
\end{cases}
\]

### Input and suspension

For an action node that awaits user input,

\[
\delta_{action}(S_t)=
\begin{cases}
(n_t,C_t,K_t,awaiting\_input),\ p(C_t), & I_t=\varnothing \\
(next(n_t),C_t[x\leftarrow I_t],K_t,running),\varnothing, & V(I_t)=1 \\
(n_t,C_t,K_t,awaiting\_input),\ e_{validation}, & V(I_t)=0
\end{cases}
\]

where \(p\) renders the prompt, \(x\) is the node's `input_variable`, and \(V\) is its validation predicate. The first case emits a prompt and suspends; valid input is written into context before execution resumes.

### Branching and context updates

A choice node selects its successor using

\[
n_{t+1}=cases_{n_t}\left(eval(expression_{n_t},C_t)\right)
\]

and uses `default` when there is no matching case. An `if` node behaves as

\[
n_{t+1}=
\begin{cases}
then(n_t), & eval(condition,C_t)=true \\
else(n_t), & eval(condition,C_t)=false
\end{cases}
\]

An assignment transforms context according to

\[
\boxed{C_{t+1}=C_t\oplus A(C_t)}
\]

where \(\oplus\) merges evaluated values into the current context.

### External commands

For an HTTP or other external command,

\[
R_t=F_{external}(template(request,C_t))
\]

and mapped response values update context:

\[
C_{t+1}=C_t\oplus extract(R_t,outputMap)
\]

Success follows `next`; failure follows `on_error` when an error route is defined.

### Execution to an observable boundary

A VM invocation can execute multiple nodes. Define the quiescent status set

\[
Q=\{awaiting\_input,suspended,completed,failed\}.
\]

Execution is the repeated application

\[
S_0\xrightarrow{\delta_W}S_1\xrightarrow{\delta_W}\cdots\xrightarrow{\delta_W}S_k
\]

where

\[
\boxed{k=\min\{j\geq0\mid \sigma_j\in Q\}}
\]

and therefore

\[
\boxed{Run_W(S_0)=\delta_W^{\,k}(S_0)}.
\]

A node transition makes one state change; a VM invocation performs transitions until suspension, completion, or failure.

### Durable suspension and resumption

For a suspended session \(s\), the state store \(D\) contains

\[
\boxed{D[s]=serialize(S_k)}.
\]

When new input arrives,

\[
\boxed{S_{k+1}=\delta_W(deserialize(D[s]),I_{k+1})}.
\]

If execution suspends again, its new state replaces the previous value in \(D[s]\). Thus, a suspended workflow is data in the state store rather than a blocked thread.

The complete durable behaviour is

\[
\boxed{
D_{t+1}[s],O_t=
Persist\left(
Run_W\left(Restore(D_t[s])\oplus I_t\right)
\right)
}
\]

### Example: SapoExpress WAEC routing

Suppose SapoExpress starts at `main_menu`:

\[
S_0=(main\_menu,C_0,\varnothing,running).
\]

With no input, the action emits the main menu and reaches `awaiting_input`. If the user enters `3`, then

\[
C_1=C_0[main\_choice\leftarrow "3"]
\]

and `route_main` evaluates

\[
eval(\$main\_choice,C_1)="3".
\]

Consequently,

\[
n_2=cases_{route\_main}["3"]=waec\_menu.
\]

The WAEC menu then emits its prompt and suspends. If a user chooses wholesaler registration, later transitions collect `merchant_name`, `merchant_email`, and `merchant_pin`, after which the command node computes

\[
R=HTTPPost(/waec/create\text{-}merchant,\{merchantName,phoneNumber,email,pin\}).
\]

The final observable response is

\[
O=coalesce(R.body.message,fallbackMessage).
\]

### Compact behavioural equation

The engine's complete behaviour can therefore be summarized as

\[
\boxed{
\mathcal{B}_W(s,i)=
Persist_s\left[
\delta_W^{\,k}\left(Restore(s)\oplus i\right)
\right]
}
\]

subject to

\[
k=\min\left\{j:\ status(\delta_W^{\,j}(S))\in Q\right\}.
\]

In words: **restore the workflow state, merge new input, execute workflow-defined transitions until the next observable boundary, return the output, and persist the resulting state when continuation is possible.** The model is deterministic for a fixed workflow, state, and input, except where external capabilities introduce nondeterministic results.
