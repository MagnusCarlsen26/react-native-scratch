# Building React Native from scratch

This guide walks you through building a small React Native (RN) clone yourself, from a
`.tsx` component file down to pixels on screen. You write every layer in between: the
transpiler, the bundler, the renderer, the bridge, JSI, the shadow tree, layout, mounting,
the native views and the drawing code.

Five things are given, because none of them are React Native:

- **React** (`react` and `react-reconciler` from npm). RN doesn't contain its own React
  either: it plugs a renderer into the same reconciler React DOM uses. Your work starts at
  that plug-in point, the host config.
- **QuickJS** (the JS engine). RN treats Hermes as a black box behind JSI; you do the same.
- **SDL3**, used only to open a window, receive mouse events and put your pixel buffer on
  screen. Every pixel in that buffer is drawn by your code.
- **The C++ standard library** (threads, mutexes, containers).
- **Node**, only to run your build tools, the same way it runs Metro and Babel. It never
  ships inside the app.

This is a guide, not a tutorial. It tells you what to build, why it exists, what to watch
out for and how to know you're done. It does not tell you how to write it.

---

## Progress

- [x] Stage 0: Setup and the spec
- [ ] Stage 1: Pixels
- [ ] Stage 2: The view toolkit
- [ ] Stage 3: The engine, threads and the JS environment
- [ ] Stage 4: The bridge
- [ ] Stage 5: Shadow tree and layout
- [ ] Stage 6: Build tools I (lexer, modules, bundler)
- [ ] Stage 7: React as a dependency (the host config contract)
- [ ] Stage 8: The Paper renderer and the `react-native` package
- [ ] Stage 9: Build tools II (JSX and TypeScript)
- [ ] Stage 10: Native modules over the bridge
- [ ] Stage 11: Feel the pain
- [ ] Stage 12: JSI
- [ ] Stage 13: TurboModules
- [ ] Stage 14: Fabric I (immutable shadow nodes, persistent reconciler)
- [ ] Stage 15: Fabric II (commit, layout, diff, mount)
- [ ] Stage 16: Fabric III (events and synchronous layout)
- [ ] Stage 17: Compare and read the real thing

---

## Rules of the road

1. **Your demo app is the spec.** You write `App.tsx` in Stage 0. Every layer implements
   only what that file needs. If `App.tsx` doesn't use template literals, your lexer
   doesn't support them. This is what keeps the project small.
2. **Thin slice first, then deepen.** Get something on screen through every layer before
   making any one layer good. Building strictly top to bottom means weeks with nothing to
   see.
3. **Read the real source after you build each piece, not before.** Each stage ends with a
   "Read after" list. Having written your own version is what makes RN's code readable. If
   you're stuck for more than a day, read it early. That's fine.
4. **Keep a `NOTES.md`.** Each stage has questions. Answer them in your own words. If you
   can't, you haven't finished the stage, even if the checkpoint passes.
5. **Old architecture first, then new.** Part 2 builds the bridge on purpose. Part 3
   replaces it. The new architecture only makes sense once you've felt what it fixes.

Each stage has the same shape: **Goal**, **Build**, **Questions**, **Traps** (where people
usually get stuck), **Checkpoint** (an observable result that proves the stage works) and
**Read after**.

**About reading RN source:** RN has been deleting old-architecture code. For anything about
the bridge, Paper or the old UIManager, browse the `v0.72.0` tag of
`facebook/react-native`. For the new architecture, `main` is fine. Paths below are relative
to `packages/react-native/` unless stated otherwise. React's own source lives in
`facebook/react`.

---

## The big picture

### The pipeline

```text
App.tsx
  │  your transpiler (strip types, JSX → createElement)
  │  your bundler (modules → one file)
  ▼
bundle.js
  │  native host starts, JS thread loads the bundle into QuickJS
  ▼
AppRegistry.runApplication(rootTag)
  │  React (from npm): render phase → commit phase
  ▼
host config (the renderer)
  │  old: JSON messages over the bridge     new: direct C++ calls through JSI
  ▼
shadow tree → layout (flexbox) → mount instructions
  ▼
native view tree (your mini UIKit)
  ▼
draw into framebuffer → SDL shows it
```

### Old architecture (Part 2)

```text
 JS thread                       Shadow thread                  UI thread (main)
 ─────────                       ─────────────                  ────────────────
 bundle on QuickJS
 React + reconciler (mutation mode)
 Paper host config
   createView / updateView /
   manageChildren
        │
        ▼
 MessageQueue (batched JSON) ──async──► UIManager
                                        shadow tree (mutable)
                                        flex layout
                                        view ops + frames ──async──► view tree
                                                                     draw → pixels
 receiveEvent(tag, 'press') ◄───────────async JSON──────────────── hit test ◄── click
```

### New architecture (Part 3)

```text
 JS thread                                                       UI thread (main)
 ─────────                                                       ────────────────
 bundle on QuickJS
 React + reconciler (persistent mode)
 Fabric host config
   createNode / cloneNode / appendChild ──JSI, sync──► C++ shadow nodes (immutable)
   completeRoot ──► commit → layout → seal → new revision
                                               │
                                               └─ "revision ready" ──► pull latest revision
                                                                       diff against mounted
                                                                       apply mutations → pixels
 handler(instanceHandle, 'press') ◄──── event queue ◄───────────────── hit test ◄── click

 TurboModules: C++ host objects, called through JSI, created lazily
```

---

## Suggested repo layout

```text
react-native-scratch/
  GUIDE.md
  NOTES.md
  package.json         react and react-reconciler, the only npm dependencies
  app/                 App.tsx (the spec)
  tools/               lexer, transpiler, bundler (JS, run with Node)
  packages/
    react-native/      View, Text, Pressable, StyleSheet, AppRegistry,
                       Paper and Fabric host configs, bridge JS side
  native/
    platform/          window (SDL), framebuffer, canvas, bitmap font
    views/             View, TextView, ViewRegistry
    runtime/           task queues, JS thread, event loop, QuickJS embedding, JSI
    layout/            flexbox subset (shared by both architectures)
    bridge/            old: message queue, JSON parser, UIManager, shadow tree
    fabric/            new: shadow nodes, commit, differ, mounting
    modules/           native modules (Storage, test modules)
  third_party/
    quickjs/           vendored quickjs-ng
```

Write `packages/react-native` in plain modern JS. Only the app is `.tsx`, and React's npm
files are CommonJS that never go through your transpiler. That keeps the transpiler small:
it only has to handle the syntax your app uses.

---

# Part 1: The platform

## Stage 0: Setup and the spec

**Goal.** A C++ project that builds against QuickJS and SDL3, plus an `App.tsx` that
defines what every later stage has to support.

**Build.**

- [x] Install `cmake` (`sudo pacman -S cmake`). SDL3 is already installed.
- [x] QuickJS isn't in pacman. Vendor the quickjs-ng source into `third_party/quickjs` and
  compile its C files into a static library in your build.
- [x] A `main.cpp` that links both.
- [x] Write `app/App.tsx`. It won't run for many stages; it's the target. Make it use:
  - a root `View` with `flex: 1`, padding and a background color
  - a heading `Text`
  - a counter: a `Text` showing a number and two `Pressable`s (+1 and −1)
  - a row of three boxes with `flex: 1`, `2` and `1`, plus some `justifyContent` and
    `alignItems` variety
  - a seconds counter driven by `useEffect` and `setInterval`
  - a list held in state, rendered with keys: an "Add" button appends an item, and pressing
    an item removes it
  - persistence: the count loads from a `Storage` native module on mount and saves on
    every change
  - the tooltip test: a box whose height depends on wrapped text, with a tooltip that
    `useLayoutEffect` positions directly below the box after measuring it
  - a few TypeScript features: a `Props` interface, typed parameters, one `type` alias and
    one generic call such as `useState<number>(0)`

**Questions.**

- List every syntax feature `App.tsx` uses. That list is your transpiler's spec.

**Checkpoint.** The binary builds, creates a QuickJS runtime, evaluates `1 + 1` and prints
`2`.

---

## Stage 1: Pixels

**Goal.** Own every pixel. SDL opens the window, hands you input events and shows a buffer
you filled. Nothing else.

**Build.**

- [x] A window and a main loop on the main thread.
- [x] A framebuffer: a width × height array of 32-bit pixels, shown through a streaming
  texture whenever you redraw.
- [x] Canvas primitives: clear, fill rectangle, and a clip-rectangle stack (push and pop).
- [x] Draw text from a bitmap font at integer scales (A–Z and 0–9).
- [ ] `measureText(text, scale, maxWidth)` returning width and height with word wrapping.
  **Deferred until Stage 5**, when layout needs to measure text.
- [x] Redraw only when something changed. Otherwise block waiting for events.

**Questions.**

- Why should the canvas know nothing about views?
- What does clipping need to do for a child that overflows its parent?

**Traps.**

- With display scaling, the window's pixel size differs from its logical size. Size the
  buffer from the pixel size.
- For the font, `font8x8` (public domain) is 128 glyphs × 8 bytes. Copying the glyph table
  is fine: it's data, not logic.

**Checkpoint.** A window showing overlapping colored rectangles, one rectangle clipped by
another, and wrapped text at two sizes. Resizing the window re-wraps the text.

**Read after.** Nothing in RN. RN never draws pixels. On Android that's Skia and the View
system; on iOS, Core Animation. You built the part RN delegates to the platform.

---

## Stage 2: The view toolkit

**Goal.** A retained tree of native views: your stand-in for `UIView` and
`android.view.View`. Ultimately, RN's whole job is to create and update these.

**Build.**

- [x] `View`: a frame relative to its parent (x, y, width, height), a background color and a
  list of children. It draws itself, then draws its children with translation and clipping.
- [ ] `hitTest(point)` returns the deepest view containing the point. **Deferred with press handling.**
- [ ] `TextView`: a `View` that also holds text, a text color and a font scale.
- [ ] `ViewRegistry`: a map from integer tag to view, with create, look up and delete by tag.
  **Deferred until Stage 4**, when the bridge needs to look up views by tag.
- [ ] Input: mouse down and mouse up on the same view count as a "press" on that view's tag.
  **Deferred for now.**

**Questions.**

- Why identify views by integer tags rather than pointers once another thread, and later
  another language, is involved?
- Which operations must the registry offer so that someone else can build and edit the tree
  remotely? That list becomes your UIManager's command set.

**Checkpoint.** A hard-coded tree, built only through the registry, draws correctly.
Clicking prints the tag of the deepest view, and a hard-coded press handler changes a
view's background color.

**Read after.** Android `ReactViewGroup` and iOS `RCTView` (old) or
`RCTViewComponentView` (Fabric). Note how ordinary they are: platform views with a few
extra props.

---

# Part 2: The old architecture

## Stage 3: The engine, threads and the JS environment

**Goal.** Run JavaScript on its own thread, with an event loop you wrote, while the UI
thread stays responsive.

**Build.**

- [ ] A task queue: `post(fn)` from any thread, run on the owning thread. Make two of them: the
  UI queue, drained by the SDL loop, and the JS queue, owned by a dedicated JS thread.
- [ ] Wake the UI thread by pushing an SDL user event from the posting thread.
- [x] Create the QuickJS runtime and context on a dedicated JS thread and evaluate a startup
  expression there. All runtime access stays on that thread.
- [ ] The JS event loop: wait for the next task or the nearest timer deadline, run it, then
  drain microtasks (QuickJS's pending jobs) before the next task.
- [ ] Globals, written against QuickJS's C API: `console.log`, `console.warn` and
  `console.error`; `setTimeout`, `clearTimeout`, `setInterval` and `clearInterval`, backed
  by a timer heap on the JS thread; `setImmediate`; `queueMicrotask`; `performance.now()`;
  and `global` as an alias of `globalThis`, since RN-style code expects it. React's
  scheduler looks for several of these at startup (Stage 7).
- [ ] Load a JS file from disk and evaluate it. Print exceptions with their stack traces.

**Questions.**

- What does QuickJS give you, and what doesn't it? Hermes gives RN exactly the same: the
  language and nothing else.
- Why must all engine access happen on one thread?
- When exactly do promise callbacks run relative to timers, and who decides that?

**Traps.**

- QuickJS values are reference counted. Every value you create or receive must be freed
  exactly once. Wrap them in an RAII type now, or you'll chase leaks and crashes later.
- SDL video and event calls must stay on the main thread. JS gets the extra thread, not
  the UI.

**Checkpoint.** A script that logs, schedules timers out of order and resolves promises
prints in the correct order. A script that busy-loops for 3 seconds doesn't freeze the
window: you can still click, and Stage 2's press handler still works.

**Read after.**

- `ReactCommon/cxxreact/MessageQueueThread.h`: RN's task queue.
- `ReactCommon/runtimeexecutor/`: `RuntimeExecutor`, meaning "run this on the JS thread
  with the runtime".
- `ReactCommon/react/runtime/TimerManager.cpp`: how today's RN implements timers natively,
  close to what you just did.
- `Libraries/Core/Timers/JSTimers.js` at `v0.72.0`: the old way, timers as a native module
  called over the bridge.

---

## Stage 4: The bridge

**Goal.** JS controls native views without sharing anything: every command is serialized,
batched and sent asynchronously. This is RN's original architecture in miniature.

**Build.**

- A native module registry: modules with numeric IDs, each with numbered methods. The
  first module is `UIManager`, with methods like those in RN: `createView(tag, viewName,
  rootTag, props)`, `updateView(tag, viewName, props)`, `setChildren(tag, childTags)` and
  `manageChildren(tag, ...)` for inserting and removing children by index.
- At startup, native injects a config global describing every module and method, like RN's
  `__fbBatchedBridgeConfig`. JS generates proxy objects from it.
- The JS-side `MessageQueue`: each call appends `(moduleId, methodId, args)` to a queue,
  and the queue is sent as one JSON string.
- Flush the queue the way RN did. When native calls into JS (`callFunctionReturnFlushedQueue(
  module, method, args)`), the JS side returns its pending queue as the return value. As an
  escape hatch, if the queue has waited more than about 5 ms, JS calls
  `nativeFlushQueueImmediate` itself.
- A JSON parser in C++. Write it yourself.
- Native-to-JS calls go to JS modules registered by name, through the same path. For
  events, native calls `receiveEvent(tag, 'press')`.
- UI operations are applied on the UI thread to the `ViewRegistry`, followed by a redraw.
  For now, props carry absolute frames (left, top, width, height). Layout comes next.
- Write the JS side by hand. No React yet.

**Questions.**

- Why batch? What would one native call per operation cost?
- How does "native calls JS, JS returns its queue" save round trips?
- What can JS never do in this design? Think about asking native a question and getting
  the answer within the same call, such as "how big is this text?"
- Who allocates tags, and why is it fine for JS to do it?

**Traps.**

- Native creates the root view and tells JS its tag (`rootTag`). RN reserves 1, 11, 21, …
  for roots. Make sure your JS tag allocator never collides with tags native creates.

**Checkpoint.** A hand-written JS counter: a box with text. Clicking sends `press` to JS;
JS increments and sends `updateView`; the text changes. Log every batch's JSON so you can
see the traffic.

**Read after** (at `v0.72.0`).

- `Libraries/BatchedBridge/MessageQueue.js`
- `Libraries/BatchedBridge/NativeModules.js`
- `Libraries/ReactNative/PaperUIManager.js`
- `ReactCommon/cxxreact/NativeToJsBridge.cpp`
- On Android, `UIManagerModule` → `UIImplementation` → `NativeViewHierarchyManager` is the
  same pipeline.

---

## Stage 5: Shadow tree and layout

**Goal.** Styles go in, frames come out. Layout runs on a native shadow tree, off the UI
thread, and the UI thread only receives final frames.

**Build.**

- A shadow thread, playing the role of iOS's shadow queue or Android's native-modules
  thread. Bridge batches go here first, not to the UI thread.
- Shadow nodes mirror the views: tag, view name, style, children and a computed frame. Some
  nodes are **virtual**: they exist in the shadow tree with no native view. Raw text will be
  one.
- Split props. Layout props (`width`, `height`, `flex`, `flexDirection`, `justifyContent`,
  `alignItems`, `padding`, `margin`) stay in the shadow tree. Paint props
  (`backgroundColor`, `color`) go to the view.
- A flexbox subset: fixed sizes, content sizing, flex grow, row and column direction,
  `justifyContent` (`flex-start`, `center`, `flex-end`, `space-between`), `alignItems`
  (`flex-start`, `center`, `flex-end`, `stretch`), padding and margin. The root's size is
  the window's size.
- Measure functions: a text shadow node asks the platform's `measureText` for its size
  under a width constraint.
- After each batch: run layout, compare frames with the previous ones, and send the UI
  thread its view operations plus only the changed frames, as one batch.
- On window resize, the UI thread tells the shadow thread the new root size, which triggers
  a relayout.

**Questions.**

- Why not run layout on the UI thread? Why not in JS?
- Why does text force layout to call into platform code?
- What does JS know about the final position of any view? Remember the answer for
  Stage 11.

**Traps.**

- Write the layout against a small interface (get style, get children, measure, set frame)
  rather than your shadow node class. Stage 15 reuses it unchanged on immutable nodes.
- Skip flex-shrink, flex-basis, wrapping and absolute positioning unless `App.tsx` needs
  them.

**Checkpoint.** The Stage 4 counter now uses flex styles: centered content and a row of
1/2/1 boxes. When the count goes from 9 to 10, the text gets wider and its siblings
reflow. Resizing the window lays everything out again.

**Read after.**

- CSS Flexbox spec, section 9 ("Flex Layout Algorithm").
- Yoga's `yoga/algorithm/CalculateLayout.cpp`. Skim it to see what the full version
  handles.
- At `v0.72.0`: iOS `RCTShadowView` and the shadow queue in `RCTUIManager`; Android
  `ReactShadowNode`.

---

## Stage 6: Build tools I (lexer, modules, bundler)

**Goal.** Turn your ES modules, plus React's CommonJS files from `node_modules`, into one
bundle file your host can load. That's Metro's job.

**Build** (JS, run with Node).

- A lexer for the JS subset you use: identifiers and keywords, numbers, strings, template
  literals only if you use them, punctuators and comments. Keep the line and column on
  every token.
- A module transform that rewrites `import` and `export` into calls on your module runtime.
  Cover default imports, named imports with `as`, namespace imports (`import * as`),
  `export default`, `export const` / `export function` and `export { a, b }`. A token stream
  with lookahead is enough; you don't need a full parser.
- A resolver: relative paths with extension probing (`.tsx`, `.ts`, `.js`, `index` files),
  `react-native` mapped to your `packages/` folder, and every other package name looked up
  in `node_modules` through the `main` field of its `package.json`.
- CommonJS support. React's npm files use `require` and `module.exports`, which already
  match the `__d` factory's parameters, so wrap them as they are. Don't run them through
  your lexer, which only knows your subset; find their `require('...')` calls with a simple
  text scan.
- The bundler: walk the dependency graph from the entry file, give each module a numeric
  ID, and wrap each one as `__d(factory, id, dependencyMap)`. Prepend a small runtime that
  defines `__d` and `__r` (require, with a module cache) plus your polyfills. End with
  `__r(entryId)`.
- Keep line numbers in the output matching the input by preserving newlines, so errors
  point at the right line. It's a cheap substitute for source maps.

**Questions.**

- QuickJS can load ES modules natively. Why does RN ship a single bundle anyway?
- Why can CommonJS files pass through untouched while ES modules need rewriting?
- What does a circular import do in your runtime?

**Traps.**

- `/` can start a regex or be division, and the lexer has to decide from the previous
  token. If your own code avoids regex literals you can skip this, but understand why it's
  hard.
- Use Node's built-in test runner (`node --test`) with input and expected-output pairs.
  Lexers break in small ways.
- React's files branch on `process.env.NODE_ENV`. Define it in your prelude, or replace it
  in the source text the way Metro does. The scan will find the `require` calls in both
  branches. That's fine: a module's factory only runs when something requires it.

**Checkpoint.** A 3–4 file test project using default, named and namespace imports, plus one
`import React from 'react'` that calls `React.createElement`, bundles into one file that
behaves the same in Node and in your host.

**Read after.** Metro's `packages/metro-runtime/src/polyfills/require.js` (in
`facebook/metro`): the real `__d` and `__r`.

---

## Stage 7: React as a dependency (the host config contract)

**Goal.** Run the real React against a host config you write, and learn exactly what React
asks of a platform. RN starts at the same place: it implements host configs for
`react-reconciler` and owns nothing above that.

Stages 6 and 7 don't depend on the native work. Do them earlier if you want a break from
C++.

**Build.**

- Install `react` and `react-reconciler`. The reconciler's version must match React's
  exactly; check its `peerDependencies`.
- Create a renderer: pass your host config to `react-reconciler`, then render an element
  tree into a root with `createContainer` and `updateContainer`.
- A mutation-mode host config that only logs. The functions that matter:
  - creation, called during the render phase: `createInstance`, `createTextInstance`,
    `appendInitialChild`, `finalizeInitialChildren`
  - updates, called during commit: `commitUpdate`, `commitTextUpdate`
  - tree changes, called during commit: `appendChild`, `insertBefore`, `removeChild`, plus
    their `...ToContainer` / `...InContainer` variants
  - context: `getRootHostContext`, `getChildHostContext`
  - commit bracketing: `prepareForCommit`, `resetAfterCommit`
- Everything else the reconciler requires can be a stub. Note which ones you stubbed and
  why that was safe.
- Run it in Node first, where `require` works directly. Then bundle it with your Stage 6
  bundler and run it in your host on QuickJS.

**Questions.**

- Which host config functions run during the render phase, and which during commit? Why
  does that split matter for a renderer that sends commands to another thread?
- Where exactly does React stop and the platform begin? Write down the functions you
  implemented for real. That boundary is precisely what RN implements.
- Which globals do React and its scheduler look for at startup, and which did your Stage 3
  environment provide? What does the scheduler fall back to when one is missing?
- Several `setState` calls in one event handler produce one commit. Where do you see that in
  the logs?

**Traps.**

- `react-reconciler`'s README lags behind its code, and the host config grows with each
  React version. When something throws "is not a function", the reconciler wanted a
  function you didn't define. Use the host configs in the matching React version's source
  as the reference list.
- React 19 has no `prepareUpdate`. `commitUpdate` receives the old and new props, and you
  diff them there.

**Checkpoint.** In both Node and your host, the logging host config prints exactly the
operations you predicted for a counter incrementing, a keyed list being reordered, an item
being removed and a component unmounting with effect cleanups. Write each prediction down
before running it.

**Read after.**

- In `facebook/react`: `packages/react-reconciler/README.md`, then
  `packages/react-noop-renderer/src/createReactNoop.js`, React's own test renderer, which
  records operations much like yours.
- Optional: Didact (pomb.us/build-your-own-react), if you get curious how the reconciler
  works inside. It's about a weekend, and nothing later in this guide depends on it.

---

## Stage 8: The Paper renderer and the `react-native` package

**Goal.** React drives your native views through the bridge: the old architecture end to
end, minus JSX.

**Build.**

- The Paper host config: `createInstance` allocates a tag and calls
  `UIManager.createView`; `finalizeInitialChildren` calls `setChildren`; `commitUpdate`
  sends only the changed props; `appendChild`, `insertBefore` and `removeChild` map to
  `manageChildren`.
- Use host context to enforce RN's rule: a raw string outside a `Text` throws "Text
  strings must be rendered within a <Text> component." Raw text inside a `Text` becomes a
  virtual `RCTRawText` node.
- A props pipeline in JS:
  - style flattening (arrays, falsy entries)
  - color strings converted to integers in JS before crossing the bridge, like RN's
    `processColor`
  - a per-view config listing which props are sent to native
- Event routing: keep a map from tag to current props, updated on every commit.
  `receiveEvent(tag, 'press')` looks up `onPress` and runs it inside a batched update.
- `packages/react-native`:
  - `View` renders the host component `'RCTView'`; `Text` renders `'RCTText'`
  - `Pressable`: `onPress` on a view, with native emitting `press`
  - `StyleSheet.create` and flattening
  - `AppRegistry.registerComponent` and `runApplication(appKey, { rootTag })`
- Startup: native loads the bundle, then calls `AppRegistry.runApplication` over the
  bridge with the root tag.

Real RN sends raw touch events and decides what counts as a press in JS (Pressability). A
native `press` event is a simplification. Revisit it if you're curious.

**Questions.**

- Why is `View` a component in user code while `RCTView` is the host component? What does
  that indirection buy?
- How does a press find the right `onPress` after several re-renders?
- What exactly crosses the bridge when one counter digit changes?

**Checkpoint.** The counter, the row of flex boxes and the seconds timer from `App.tsx`,
written by hand with `createElement`, run in your host. The batch log shows a single small
`updateView` per increment.

**Read after.**

- In `facebook/react`: `packages/react-native-renderer/src/ReactFiberConfigNative.js`
  (Paper's host config).
- At `v0.72.0`: `Libraries/Components/View/View.js`, `Libraries/Text/Text.js`,
  `Libraries/StyleSheet/flattenStyle.js`, `Libraries/StyleSheet/processColor.js`,
  `Libraries/ReactNative/AppRegistry.js` and `Libraries/Pressability/Pressability.js` (the
  real press logic, all in JS).

---

## Stage 9: Build tools II (JSX and TypeScript)

**Goal.** `App.tsx` itself goes in and a running app comes out.

**Build.**

- JSX: when `<` appears where an expression is expected, parse an element.
  - Tag name: lowercase becomes a string; Capitalized or `a.b` becomes an expression.
  - Attributes: string, `{expr}`, bare boolean and `{...spread}`.
  - Children: text, `{expr}` and nested elements. Fragments are `<>…</>`.
  - An `{expr}` can contain JSX again, so this is recursive.
  - Emit `createElement` calls.
- JSX text whitespace follows React's rule: trim each line, drop empty lines and join the
  remaining lines with a single space.
- The lexer needs a mode switch: inside JSX children, text is raw until `<` or `{`. Let the
  parser tell the lexer which mode it's in.
- TypeScript stripping, for the subset `App.tsx` uses: `interface` and `type` declarations,
  annotations on parameters, variables and return types, `as` casts, `import type`, and
  generic arguments on calls (`useState<number>`).
- To skip a type, consume a balanced run of tokens until you reach a terminator at depth
  zero. Work out which terminators apply in each position.
- Wire it into the bundler: `.tsx` and `.ts` files go through this pass before the module
  transform.

**Questions.**

- How do you tell whether `<` starts JSX, a comparison or a generic? What does TypeScript do
  in `.tsx` files, and why does `<T,>` exist?
- Why is a token-stream transform so much smaller than one built on a full syntax tree, and
  what does it give up?

**Traps.**

- An arrow function's return-type annotation can itself contain `=>` (function types). Get
  your terminators right.

**Checkpoint.** The real `App.tsx`, minus Storage and the tooltip (they come later),
bundles and runs. You change a style in `App.tsx`, rebuild, relaunch and see the change.

**Read after.** Sucrase's README section on how it works, and its JSX transformer
(`src/transformers/JSXTransformer.ts` in `alangpierce/sucrase`).

---

## Stage 10: Native modules over the bridge

**Goal.** JS calls native code that isn't UI, and gets answers back asynchronously.

**Build.**

- A `Storage` module in C++: `getItem(key)` and `setItem(key, value)`, backed by a file.
  Run it on a native-modules thread, not the UI thread.
- Callbacks: JS passes callback IDs in the arguments, and native answers through
  `invokeCallbackAndReturnFlushedQueue(callbackId, args)`. Wrap this in Promises on the JS
  side.
- Describe every module in the startup config and instantiate every module at startup.
  That's the old way, and you're doing it on purpose.
- Hook it into `App.tsx`: load the count on mount, save it on every change.

**Questions.**

- What does every native call cost, even a trivial one?
- What happens if JS calls `setItem(42)` with a number instead of a string? Who notices, and
  when?

**Checkpoint.** The count survives restarting the app. The batch log shows the request and
the callback as separate messages.

**Read after.** At `v0.72.0`: `Libraries/BatchedBridge/NativeModules.js` (`genModule`,
`genMethod`, promise methods) and the callback handling in `MessageQueue.js`.

---

## Stage 11: Feel the pain

**Goal.** Measure the old architecture's limits yourself, so the new architecture reads as a
set of fixes. Write every number in `NOTES.md`; you'll rerun these experiments in Part 3.

**Experiments.**

1. **Tooltip.** Add `UIManager.measure(tag, callback)`, which round-trips through the shadow
   thread. Implement the tooltip from `App.tsx` with it, since that's the only tool Paper
   has. Log every frame the UI thread draws, and count the frames where the tooltip is in
   the wrong place.
2. **Serialization.** Render 2,000 list items. Measure bytes per batch, time spent in
   `JSON.stringify` in JS and time spent parsing in native. Do it for the first render and
   for an update that changes one item.
3. **Busy JS.** After a press, block the JS thread for 2 seconds. What keeps working (try
   resizing the window), and what freezes?
4. **Startup.** Register 30 dummy native modules that each do some setup work. Measure the
   time from launch to the first frame.
5. **Type contracts.** Call a native method with the wrong argument types. Note where and
   how it fails.

**Questions.**

- Which of these problems come from asynchrony, which from serialization, which from eager
  startup and which from having no shared types?
- Which would a faster bridge fix, and which need a different design?

**Checkpoint.** `NOTES.md` has a number or an observation for each experiment.

---

# Part 3: The new architecture

## Stage 12: JSI

**Goal.** A C++ interface over the engine, so native code and JS can hold references to each
other and call each other synchronously, with no serialization and no queue.

**Build.**

- `Runtime` (evaluate code, global object).
- `Value`: undefined, null, bool, number, string or object. Make it move-only, freeing its
  QuickJS value when destroyed.
- `String`, `Object` (get and set properties) and `Array`.
- `Function`: call it, or create one from a C++ lambda (a "host function").
- `HostObject`: a C++ object whose property reads and writes are answered by C++ code.
- Mapping onto QuickJS:
  - host functions: a C function with attached data that holds your `std::function`
  - host objects: a class with custom property handlers and a finalizer
  - finalizers: where C++ ownership (a `shared_ptr`) is released
- Port Stage 3's globals (console, timers) onto your JSI to prove it works.

**Questions.**

- Why is JSI an interface rather than simply "the Hermes API"? What did that let RN do with
  JavaScriptCore and Hermes?
- Who owns a C++ object held by JS, and when is it freed?
- Why is a JSI call cheaper than a bridge call? What work disappears?

**Traps.**

- JSI values are only valid on the JS thread. Never capture one into a task for another
  thread; capture plain C++ data instead.
- Decide how a C++ exception becomes a JS exception, and the reverse.

**Checkpoint.** From JS, you call a C++ host function that returns an object, and read
properties from a host object. A host object is finalized (log it) after JS drops it and
garbage collection runs.

**Read after.** `ReactCommon/jsi/jsi/jsi.h`. Your version should look like a small subset of
it.

---

## Stage 13: TurboModules

**Goal.** Native modules as JSI host objects: created on first use and called synchronously
when that makes sense.

**Build.**

- A global `__turboModuleProxy(name)` that creates a module on first request and caches it.
- Each module is a `HostObject`. Looking up a property returns a host function for that
  method.
- `Storage` as a TurboModule: `getItem` synchronous (it's a small file read; decide whether
  that's acceptable), and `setItem` asynchronous, returning a Promise resolved from a
  background thread through the JS queue.
- Switch storage access to the TurboModule without changing `App.tsx`. The `react-native`
  package picks the implementation.
- Rerun Stage 11's startup and type-contract experiments.

**Questions.**

- What does lazy loading do to startup time? What does synchronous access cost when the
  native work is slow?
- How would codegen (generating the C++ glue from a TypeScript spec) fix the type-contract
  problem? You have a TypeScript lexer now; could you write it? (Stretch goal.)

**Checkpoint.** Startup time with 30 dummy modules no longer grows with the number of
modules, and storage still works.

**Read after.** `ReactCommon/react/nativemodule/core/ReactCommon/TurboModule.h` and
`TurboModuleBinding.cpp`.

---

## Stage 14: Fabric I (immutable shadow nodes, persistent reconciler)

**Goal.** The shadow tree moves into C++, JS builds it through JSI, and it becomes
immutable: every change produces a new version that shares unchanged subtrees with the old
one.

**Build.**

- A C++ `ShadowNode` with:
  - a tag and a view name
  - props, parsed into a C++ struct once, at creation
  - children (a list of `shared_ptr`s)
  - a layout result
  - an event emitter (Stage 16)

  Nodes are mutable while being built and sealed once committed.
- Nodes reach JS as objects wrapping a `shared_ptr`.
- A `nativeFabricUIManager` global with the same method names as RN's:
  - creating: `createNode(tag, viewName, rootTag, props, instanceHandle)`
  - cloning: `cloneNode`, `cloneNodeWithNewProps`, `cloneNodeWithNewChildren`,
    `cloneNodeWithNewChildrenAndProps`
  - building: `appendChild`, `createChildSet`, `appendChildToSet`
  - committing: `completeRoot(rootTag, childSet)`
- A Fabric host config in `packages/react-native` that sets `supportsPersistence` instead
  of `supportsMutation`. React then never mutates an instance: an unchanged host component
  keeps its instance, and a changed one goes through `cloneInstance`, with or without its
  children. The root's children are collected in a child set and handed over at commit,
  through `createContainerChildSet`, `appendChildToContainerChildSet`,
  `finalizeContainerChildren` and `replaceContainerChildren`. Map these onto your
  `nativeFabricUIManager` calls.
- Choose between the Paper and Fabric host configs with a flag. Each gets its own reconciler
  instance. Neither `App.tsx` nor React changes.
- For now, `completeRoot` just stores the new root as the current revision and logs it.

**Questions.**

- Why can't Fabric use mutation mode? What would a half-finished render do to a tree the UI
  thread is reading?
- When one counter digit changes, which nodes get cloned?
- Why does structural sharing make comparing two trees cheap?

**Checkpoint.** Log each revision. After one increment, the new tree shares every untouched
subtree with the old one (same pointers). Only the path from the changed `Text` up to the
root is new.

**Read after.**

- `ReactCommon/react/renderer/core/ShadowNode.h` and `Sealable.h`.
- `ReactCommon/react/renderer/uimanager/UIManagerBinding.cpp`: the real
  `nativeFabricUIManager`.
- In `facebook/react`: `packages/react-native-renderer/src/ReactFiberConfigFabric.js`, and
  the persistent-mode branches of `packages/react-reconciler/src/ReactFiberCompleteWork.js`,
  where React decides what to clone.

---

## Stage 15: Fabric II (commit, layout, diff, mount)

**Goal.** A committed tree becomes pixels. Layout runs during commit, a diff produces mount
instructions and the UI thread applies them.

**Build.**

- Commit: `completeRoot` → layout → seal → publish as the latest revision. Layout runs
  synchronously on the JS thread inside `completeRoot`, reusing your Stage 5 flexbox through
  its interface. Layout may only write into nodes that aren't sealed yet, so clone the ones
  that need new layout.
- Commits can come from any thread. A window resize commits a re-laid-out clone of the
  current tree from the UI thread. Guard publishing a revision with a mutex, or compare
  revision numbers and retry, as RN does.
- The differ compares the last mounted revision with the latest one:
  - same node pointer: skip the whole subtree
  - same tag with different props or layout: `Update`
  - children compared by tag: `Create`, `Insert`, `Remove`, `Delete`

  Order matters: create before insert, remove before delete.
- Mounting: when a commit finishes, notify the UI thread. The UI thread pulls the latest
  revision (not every revision), diffs it against what it mounted last and applies the
  mutations to the `ViewRegistry`. Notify at the end of the JS task, not on every
  `completeRoot`.
- No shadow thread anymore, and no JSON.
- Rerun Stage 11's serialization experiment.

**Questions.**

- Why pull the latest revision instead of pushing every commit? What happens to a revision
  that gets replaced before the UI thread reaches it?
- What did the shadow thread do in Part 2, and where did that work go?

**Checkpoint.** `App.tsx` runs on Fabric with output identical to Paper's. An increment logs
exactly one `Update` mutation; adding a list item logs one `Create` and one `Insert`.

**Read after.** Under `ReactCommon/react/renderer/`: `mounting/ShadowTree.cpp`,
`mounting/MountingCoordinator.cpp`, `mounting/Differentiator.cpp`,
`mounting/ShadowViewMutation.h` and `components/view/YogaLayoutableShadowNode.cpp`.

---

## Stage 16: Fabric III (events and synchronous layout)

**Goal.** Close the loop on Fabric and collect the payoff: JS reads layout synchronously.

**Build.**

- Event emitters. `createNode` receives an `instanceHandle`, a JS object identifying the
  fiber, and the C++ node keeps it through its event emitter. The event path:
  1. The UI thread detects a press.
  2. The event goes into an event queue for the JS thread.
  3. On the JS thread, a function registered once via `registerEventHandler(fn)` is called
     with `(instanceHandle, 'press', payload)`.
  4. React finds the fiber's current props and calls `onPress`.
- `measure(node)` reads layout from the newest committed version of that node. The node JS
  holds may be an older clone, so look up the newest one in the current revision. It
  returns synchronously.
- The tooltip: in `useLayoutEffect`, measure the box and set the tooltip's position with
  `setState`. React flushes updates made inside layout effects synchronously, before the
  commit returns, so the UI thread only ever pulls the final revision.
- Remove the bridge entirely from the Fabric build. That's "bridgeless" RN.
- Rerun Stage 11's tooltip and busy-JS experiments.

**Questions.**

- Why can `useLayoutEffect` measure correctly here but not on Paper? Name the two things
  that make it work.
- Why is an instance handle better than a map from tag to props?
- If the JS thread is blocked when the event arrives, did Fabric fix Stage 11's busy-JS
  problem? Why is that the expected answer? And why does resizing still work on both
  architectures?

**Checkpoint.** Zero frames with the tooltip in the wrong place on Fabric, at least one on
Paper, with the same `App.tsx` on both.

**Read after.**

- Under `ReactCommon/react/renderer/`: `core/EventEmitter.h`, `core/EventDispatcher.h`,
  and `uimanager/UIManager.cpp` (look for `getNewestCloneOfShadowNode`).
- In `facebook/react`:
  `packages/react-native-renderer/src/ReactFabricEventEmitter.js`.

---

# Part 4: Wrap up

## Stage 17: Compare and read the real thing

**Build.**

- Run `App.tsx` on both architectures from the same build, switched by a flag.
- In `NOTES.md`, fill in a comparison table from your Stage 11 experiments, run on both
  architectures.
- Read the real path end to end, in order:
  1. `AppRegistry`
  2. `ReactFiberConfigFabric.js`
  3. `UIManagerBinding.cpp`
  4. `ShadowTree.cpp` (commit)
  5. `Differentiator.cpp`
  6. platform mounting: Android `SurfaceMountingManager`, iOS `RCTMountingManager`

**Self-test.** You understand RN when you can answer these without looking anything up:

- What exactly does React Native add on top of React?
- Which host config functions run during render, and which during commit?
- What does Hermes provide, and what does it not?
- Where does layout happen in each architecture, on which thread, and why?
- What is a tag, who allocates it and why does that matter?
- Why did the bridge batch, and why did native calls into JS return the queue?
- Why does Fabric need the reconciler's persistent mode?
- How does structural sharing make diffing cheap?
- What makes a TurboModule lazy, what makes it synchronous, and what does synchronous cost?
- Trace a click all the way to a re-render and back to pixels, in both architectures.
- What does `useLayoutEffect` guarantee on Fabric that it couldn't on Paper?
- What did the new architecture not fix?

## Stretch goals

- **Concurrent rendering.** Create the root in concurrent mode, render an expensive update
  inside `startTransition`, interrupt it with a press, and show that the mounted tree is
  untouched on Fabric. Then work out why RN only enabled concurrent features with the new
  architecture.
- **Codegen.** Generate TurboModule C++ glue from a TypeScript spec, using your own lexer.
- **ScrollView.** Native scroll offset and clipping, and why scroll events are a throughput
  problem across the JS/native boundary.
- **Native-driven animation.** Send an animation description once and run it on the UI
  thread, versus per-frame updates from JS (the idea behind `useNativeDriver`).
- **Fast Refresh.** A dev server, a socket, re-evaluating one module in place while keeping
  component state.
- **Nested Text.** Spans with different colors flattened into one styled string for
  measurement and drawing.
- **View flattening.** Skip creating native views for Views that only affect layout.
- **TextInput.** A controlled text input on Paper versus Fabric.
