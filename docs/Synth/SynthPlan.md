# Grain Synth Plan

## 1. Project Goal

Develop a modular, extensible and efficient audio synthesis framework as part of Grain.

The system is based on a node-and-wire architecture. Each node represents an independent audio processing unit, owns its parameters and internal state, and implements its own rendering logic.

The architecture should support both simple synthesizers and complex audio processing graphs without requiring changes to the central graph or rendering engine when new node types are introduced.

The implementation should use modern C++ and integrate naturally with the existing Grain framework.

## 2. Architectural Principles

### 2.1 Extensible Node System

New node types must be addable without modifying the general graph structure or render engine.

- A common abstract `Node` interface defines the node contract.
- Concrete node types derive from `Node`.
- Nodes are instantiated independently.
- Node creation can be extended through a registry or factory mechanism.
- The graph and render engine must not depend on concrete node implementations.

Examples of node types:

- Oscillators
- ADSR envelopes
- Mixers
- Amplifiers
- Filters
- LFOs
- Samplers
- Audio inputs and outputs
- Custom user-defined nodes

### 2.2 Node-Owned DSP

Each node owns its parameters, internal state and DSP implementation.

A node is responsible for:

- Declaring its inputs and outputs.
- Validating its configuration.
- Preparing its internal resources.
- Initializing and resetting its state.
- Processing audio blocks.
- Managing its own processing state.

The node's rendering implementation belongs directly to the node or to reusable DSP components owned by it.

### 2.3 Explicit Connectors

Nodes communicate through explicitly declared input and output connectors.

Every connector defines:

- A unique identifier within its node.
- A signal type.
- A channel layout.
- Its direction (input or output).

Initial signal types should include:

- Audio
- Control

The architecture should allow additional signal types, particularly MIDI and event data, without requiring fundamental changes to the graph.

### 2.4 Efficient and Real-Time-Safe Rendering

The rendering process must be suitable for real-time audio applications.

The audio processing thread must not perform:

- Dynamic memory allocation or deallocation.
- JSON parsing or configuration loading.
- Blocking operations.
- Mutex locking.
- Unpredictable resource initialization.
- File access.

All necessary memory, buffers, lookup tables and processing resources must be allocated and prepared before rendering starts.

Processing should operate on audio blocks rather than individual samples wherever practical.

### 2.5 Compiled Graph

The editable graph and the executable render structure should be separate concepts.

Before rendering, the graph is validated and compiled into an efficient execution plan.

Compilation is responsible for:

- Validating nodes and connections.
- Checking connector compatibility.
- Detecting invalid dependencies.
- Resolving processing order.
- Identifying feedback paths.
- Allocating and assigning buffers.
- Preparing nodes.
- Creating the executable render structure.

The resulting execution plan should minimize overhead during rendering.

### 2.6 Independent Node Instances

Every node instance owns its own parameters and processing state.

Multiple instances of the same node type must be able to operate independently.

For example, two WaveOscillatorNodes may use different waveforms, frequencies, amplitudes and internal wavetable data.

Shared immutable resources may be supported where this improves memory efficiency.

### 2.7 Serializable Configuration

The complete graph configuration must be serializable to JSON.

JSON describes:

- Global audio settings.
- Node types and unique node identifiers.
- Node-specific parameters.
- Input and output connectors where necessary.
- Connections between nodes.
- Optional graph metadata.

The JSON loader creates the graph using the node registry.

Node-specific JSON parsing should belong to the corresponding node type, not to a central collection of type-specific parsing logic.

The format should support versioning to allow future extensions and migration of older configurations.

### 2.8 Future Extensibility

The architecture should leave room for future functionality without requiring fundamental redesign.

Potential extensions include:

- MIDI input and output.
- Event-based processing.
- Control-rate modulation.
- Polyphonic synthesis.
- Voice management.
- Filters and effects.
- External audio inputs and outputs.
- User-defined nodes.
- Shared resources and waveform libraries.
- Runtime parameter changes.
- Graph editing and recompilation.

These features do not all need to be implemented initially.

### 2.9 Feedback Support

The graph must support feedback connections.

Feedback must be handled explicitly during graph compilation and execution.

The architecture must distinguish between:

- Ordinary feed-forward connections.
- Feedback connections.
- Connections that introduce a defined processing delay.

Feedback paths must not result in uncontrolled recursive processing or undefined execution order.

The initial implementation should support block-based feedback using explicit delay or state-buffer mechanisms.

The design should leave room for sample-level feedback and more advanced feedback processing later.

### 2.10 Flexible Rendering Destinations

Rendering must support multiple output destinations without coupling the graph to a specific destination.

Initial destinations:

- A `Grain::Signal`.
- A continuous audio stream.

The rendering interface should be independent of the destination.

The graph produces audio blocks, which can be consumed by different output implementations.

The stream implementation must respect real-time constraints, while rendering into `Grain::Signal` should support offline rendering and file export.

## 3. Architectural Components

### Node

Abstract base class for all processing nodes.

Defines the common node interface and lifecycle.

### Concrete Nodes

Implement individual processing functions.

Examples:

- `SineOscillatorNode`
- `WaveOscillatorNode`
- `ADSRNode`
- `MixerNode`
- `AmplifierNode`

### Connector

Describes an input or output of a node, including signal type and channel layout.

### Wire

Describes a connection between an output connector and an input connector.

### AudioGraph

Owns node instances and wires.

Provides graph construction, modification and validation.

### NodeRegistry

Provides extensible creation of node instances by type identifier.

### AudioGraphCompiler

Validates and compiles an editable graph into an executable processing structure.

### AudioRenderPlan

Contains the prepared execution structure, processing order, buffers and feedback state.

### AudioRenderEngine

Executes the compiled render plan in audio blocks.

### AudioRenderOutput

Abstracts the destination of rendered audio.

Initial implementations:

- `SignalRenderOutput`
- `StreamRenderOutput`

### JSON Configuration

Loads and saves graph configurations, including node-specific settings and connections.

## 4. Implementation Roadmap

Implementation should proceed incrementally. Each step should have focused tests before the next step begins.

### Phase 1: Core Architecture

1. Define the abstract `Node` interface.
2. Define connector and signal types.
3. Define node identifiers and connection identifiers.
4. Implement a minimal `AudioGraph` that owns nodes.
5. Implement wires and connection validation.

### Phase 2: Rendering Infrastructure

6. Define audio processing context and block handling.
7. Implement graph compilation.
8. Implement buffer allocation and assignment.
9. Implement the initial execution plan.
10. Implement block-based graph execution.
11. Implement explicit block-based feedback support.

### Phase 3: First Processing Nodes

12. Implement `SineOscillatorNode`.
13. Implement `ADSRNode`.
14. Implement `MixerNode`.
15. Implement `AmplifierNode`.
16. Implement `WaveOscillatorNode`.
17. Implement reusable `WaveOscillatorGenerator`.

### Phase 4: Rendering Destinations

18. Implement rendering into `Grain::Signal`.
19. Implement continuous stream rendering.
20. Add tests for offline and streaming rendering.

### Phase 5: JSON Configuration

21. Define the JSON graph format.
22. Implement the node registry.
23. Implement node-specific parameter serialization.
24. Implement graph loading and validation.
25. Implement graph serialization and saving.
26. Add configuration versioning.

### Phase 6: Advanced Capabilities

27. Add control-rate signals and modulation.
28. Add MIDI and event connectors.
29. Add polyphonic synthesis and voice management.
30. Add filters and effects.
31. Extend feedback capabilities.
32. Evaluate graph updates and runtime parameter changes.

## 5. Testing and Quality

Every component must have focused unit tests.

Testing should cover:

- Correct node initialization.
- Parameter validation.
- Connector compatibility.
- Graph construction and validation.
- Processing order.
- Buffer assignment.
- Feedback stability and correctness.
- Audio output correctness.
- Independent node state.
- JSON loading and saving.
- Real-time safety constraints.
- Offline and streaming rendering.

Audio tests should include both numerical assertions and rendered audio comparisons where appropriate.

Performance should be measured and monitored as the system develops.

## 6. General Development Principles

- Implement one architectural step at a time.
- Keep interfaces small and explicit.
- Prefer composition over unnecessary inheritance.
- Avoid central type-specific switches.
- Separate graph construction from rendering.
- Keep real-time processing predictable.
- Prefer reusable DSP components.
- Test each step before extending the architecture.
- Avoid implementing future features prematurely.

The primary goal is a clean, efficient and extensible foundation that can grow without accumulating architectural compromises.