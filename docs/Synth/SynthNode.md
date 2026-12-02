# SynthNode

## Purpose

A `Grain::Synth::Node` is the fundamental building block of the Grain Synth system.

Each node represents an independent processing element in an audio graph. It can generate, transform, combine or otherwise process audio signals.

Examples include:

- Oscillators
- Envelope generators (ADSR)
- Amplifiers
- Mixers
- Filters
- Audio outputs
- MIDI and control signal processors

The node system must be extensible. New node types should be implementable without requiring changes to the audio graph or render engine.

## 1. Identity

Every node has two identifiers:

### Internal ID

- Every node has an internal, unique ID.
- The ID is assigned automatically by `AudioGraph` when the node is added.
- The ID is managed internally and cannot be supplied by the user or programmer.
- The ID is used by the graph to identify nodes and establish connections.
- The ID remains unchanged during the node's lifetime within the graph.
- ID `0` is reserved for nodes that have not yet been added to a graph.

The ID type is `NodeId`, based on `std::uint64_t`.

### Name

- Every node has a human-readable name.
- The name is supplied when the node is constructed.
- Node names must be unique within an individual graph.
- The name can be used to find a node through `AudioGraph::elementBy(name)`.
- The name is independent of the internal ID.

Changing a node's name must not affect its connections or internal identity.

## 2. Ownership

- An `AudioGraph` owns the nodes it contains.
- A node can belong to at most one graph at a time.
- Nodes are created independently and transferred to the graph when added.
- The graph is responsible for assigning internal IDs.
- The graph is responsible for enforcing name uniqueness.

The node itself does not manage graph ownership or connections.

## 3. Node Types

`Node` is an abstract base class.

Concrete node types derive from it and implement their own functionality.

Each concrete node is responsible for:

- Its own parameters and configuration.
- Its internal DSP state.
- Its input and output connectors.
- Its preparation and initialization requirements.
- Its audio or control signal processing.
- Resetting its internal state.

The base class should contain only functionality genuinely shared by all node types.

Adding a new node type must not require modifying `Node`, `AudioGraph` or `AudioRenderEngine`.

## 4. Connectors

Nodes expose explicit input and output connectors.

Connectors define:

- A connector name.
- A signal type.
- A channel layout.
- Any additional connection constraints.

The graph uses connector information to validate connections between nodes.

A node is responsible for defining which connectors it provides and how they are used.

## 5. Processing Lifecycle

Nodes participate in a defined lifecycle.

### Construction

The node is constructed with its name and node-specific configuration.

At this point, it does not yet belong to an audio graph.

### Graph Registration

When added to an `AudioGraph`:

- The graph checks that the name is unique.
- The graph assigns an internal ID.
- The graph takes ownership of the node.

### Preparation

Before audio processing begins, the node receives the processing configuration it needs.

This can include:

- Sample rate.
- Audio block size.
- Channel configuration.
- Other processing resources.

Preparation may allocate memory or generate resources. It must not happen on the real-time audio processing thread.

### Processing

During audio rendering, the node processes its inputs and produces its outputs.

Processing must be deterministic and real-time safe:

- No dynamic memory allocation or deallocation.
- No blocking locks.
- No file access.
- No JSON parsing.
- No unpredictable resource initialization.

All required resources must be prepared beforehand.

### Reset

Every concrete node implements `reset()`.

Resetting returns its internal processing state to a defined initial state without changing its identity, name or configuration.

## 6. Independent Instances

Every node instance owns its own parameters and processing state.

Multiple instances of the same node type must be able to operate independently.

For example, two oscillator nodes may use the same waveform-generation implementation while maintaining different frequencies, phases and processing states.

Immutable resources and reusable algorithms may be shared where appropriate.

## 7. Configuration and Serialization

Nodes must support serialization as part of the audio graph configuration.

A serialized node should describe:

- Its name.
- Its node type.
- Its parameters and configuration.

The internal ID is managed by the graph and should not be required as user-defined configuration.

Each concrete node type is responsible for interpreting and serializing its own node-specific settings.

The graph configuration describes connections between nodes.

JSON parsing and serialization must happen outside the real-time audio processing thread.

## 8. Extensibility

The node architecture must allow future support for:

- Audio signals.
- Control and modulation signals.
- MIDI events.
- Polyphonic processing.
- Effects and processors.
- Custom user-defined node types.
- Feedback and delay-based processing.

The base node interface should not impose assumptions that prevent these extensions.

## 9. Design Principles

The following principles guide the implementation:

1. A node owns its own processing state.
2. A node defines its own parameters and connectors.
3. A node implements its own processing behaviour.
4. The graph manages ownership, identity and connections.
5. The graph does not need to know the internal implementation of individual node types.
6. The render engine executes a compiled processing plan rather than managing node-specific DSP.
7. All resource-intensive preparation happens before real-time rendering.
8. Node instances remain independent, even when they share implementations or immutable resources.

## 10. Initial Implementation Scope

The first implementation of `Grain::Synth::Node` should remain deliberately small.

It should provide:

- Internal `NodeId`.
- Human-readable name.
- Virtual destructor.
- Abstract `reset()` function.
- Graph-only access to internal ID assignment.

Connectors, preparation, processing contexts and other DSP interfaces will be introduced separately when their responsibilities and interactions are defined.

This keeps the base class small and avoids coupling node identity to the eventual processing architecture.