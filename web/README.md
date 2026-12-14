# BloomML web — shared UI

The product is the ESP-served native React/shadcn panel; target and current limitations: [product direction](../docs/PRODUCT_DIRECTION.md), [native panel](../docs/NATIVE_ADMIN.md), [current status](../docs/CURRENT_STATUS.md). Input/Targets/Output configure actual ESP state; Processing observes, no manual process wiring. Existing owner-proof/draft-only behavior is baseline, not accepted target.

Developer/research routes: `/` draft DeviceProfile v2 editor, `/lab/profile-v1` historical fixed profile, `/lab/v5` research JSON, `/chamber-3d` geometry preview. These are not the product runtime or alternate control engines. Keep schemas separate. Existing typed domain: `src/domain/ipo-catalog.ts`, `ipo-profile.ts`, `../schemas/device-profile.v2.schema.json`.

Build: Node.js 22, pnpm 11.10.0, React 19/TypeScript, Vite, Tailwind/Radix. Existing `pnpm --dir web dev`, typecheck/lint/test/build; use project verification gate. Shared design system, no page-local style framework. Historical readiness and draft-only evidence: [previous README](https://github.com/MichalMatu/bloomml/blob/05c34a70de20059252f6f67c009ee6a8582d90a5/web/README.md), not current acceptance.
