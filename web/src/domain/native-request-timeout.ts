// Use the original AbortController API for older mobile browsers.
// Own cancellation for the entire request, including response consumption.
export async function withNativeRequestTimeout<T>(
  timeoutMs: number,
  run: (signal: AbortSignal) => Promise<T>,
  parent?: AbortSignal
): Promise<T> {
  const controller = new AbortController()
  const abort = () => controller.abort()
  if (parent?.aborted) abort()
  else parent?.addEventListener("abort", abort, { once: true })
  const timer = setTimeout(abort, timeoutMs)
  try {
    return await run(controller.signal)
  } finally {
    clearTimeout(timer)
    parent?.removeEventListener("abort", abort)
  }
}
