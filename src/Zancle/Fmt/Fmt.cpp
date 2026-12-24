// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Fmt/Fmt.hpp"

#include "Zancle/Fmt/FmtResult.hpp"

#include "Zancle/String/String.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/SizeT.hpp"

#include <cstdio>


namespace za::priv
{
////////////////////////////////////////////////////////////
FmtResult fmtAssembleImpl(FmtSink&                 sink,
                          const FmtSpan            fmtStr,
                          const void* const* const args,
                          const ErasedDispatchFn*  dispatchers,
                          const SizeT              argCount)
{
    const auto*       p   = fmtStr.data;
    const auto* const end = p + fmtStr.size;

    SizeT argIndex = 0u;

    while (p < end)
    {
        // Batch-copy the literal run up to the next '{' or '}'. Escapes
        // (`{{` / `}}`) interrupt the run and are emitted one char at a
        // time below -- they are rare relative to plain literal text.
        const auto* const litStart = p;
        while (p < end && *p != '{' && *p != '}')
            ++p;

        if (p > litStart)
            ZA_FMT_TRY(sink.append(litStart, static_cast<SizeT>(p - litStart)));

        if (p >= end)
            break;

        if (*p == '{')
        {
            // Escaped '{{' -> '{'
            if (p + 1 < end && p[1] == '{')
            {
                ZA_FMT_TRY(sink.appendChar('{'));
                p += 2;
                continue;
            }

            // Consteval validation in `FmtString` should catch arg/spec
            // mismatches at compile time. These branches are defensive (e.g.
            // for recursive `sink.fmt(...)` calls that already passed
            // their own consteval).
            if (argIndex >= argCount)
            {
                ZA_FMT_TRY(sink.append("<arg?>", 6u));
                ++p;
                continue;
            }

            ++p; // skip '{'

            FmtSpec spec;
            if (p < end && *p == ':')
            {
                ++p; // skip ':'
                parseFmtSpec(p, end, spec);
            }

            if (p >= end || *p != '}')
            {
                ZA_FMT_TRY(sink.append("<spec?>", 7u));
                continue;
            }

            ZA_FMT_TRY(dispatchers[argIndex](sink, args[argIndex], spec));
            ++argIndex;
            ++p; // skip '}'
        }
        else // *p == '}'
        {
            // Escaped '}}' -> '}'. Consteval forbids a bare '}', so the
            // fallback (single '}') is defensive.
            ZA_FMT_TRY(sink.appendChar('}'));
            p += (p + 1 < end && p[1] == '}') ? 2 : 1;
        }
    }

    return FmtResult::Ok;
}


////////////////////////////////////////////////////////////
namespace
{
////////////////////////////////////////////////////////////
/// \brief Shared growing-buffer loop. Doubles capacity until `formatFn`
/// reports something other than `Overflow`. On success flushes the
/// owned buffer once through `userSink`; on `Failed` propagates without
/// flushing. An `Overflow` that did not come from the buffer itself
/// (e.g. a nested fixed-size sink) is reported as `Failed`, since no
/// capacity would fix it. `formatFn` is templated so the per-iteration
/// call is inlined into the loop.
////////////////////////////////////////////////////////////
template <typename FormatFn>
[[nodiscard]] FmtResult heapFallbackLoop(const FmtSinkRef userSink, const FormatFn& formatFn)
{
    String    buf;
    SizeT     cap    = fmtScratchSize * 2u;
    FmtResult result = FmtResult::Overflow;

    // Double the capacity until the format succeeds or a non-size-related
    // formatter failure is reported. `resizeAndOverwrite` reserves exactly
    // `cap` bytes; the lambda writes into them and reports the final size.
    // RAII keeps the buffer owned by `buf`.
    while (result == FmtResult::Overflow)
    {
        buf.resizeAndOverwrite(cap,
                               [&](char* const data, const SizeT capacity) -> SizeT
        {
            FmtSink sink{data, data + capacity};
            result = formatFn(sink);

            if (result == FmtResult::Overflow && !sink.overflowed())
                result = FmtResult::Failed;

            return result == FmtResult::Ok ? sink.size() : 0u;
        });

        if (result == FmtResult::Overflow)
        {
            if (cap > static_cast<SizeT>(-1) / 2u)
                return FmtResult::Failed;

            cap *= 2u;
        }
    }

    if (result != FmtResult::Ok)
        return result;

    return userSink.append(buf.data(), buf.size());
}


////////////////////////////////////////////////////////////
/// \brief Writes `data` and a '\n' with a single `fwrite`, so that
/// concurrent lines do not interleave.
////////////////////////////////////////////////////////////
void writeLine(std::FILE* const file, const char* const data, const SizeT size)
{
    if (size >= fmtScratchSize) [[unlikely]]
    {
        String line{data, size};
        line += '\n';
        std::fwrite(line.data(), 1, line.size(), file);
        return;
    }

    char scratch[fmtScratchSize];
    ZA_MEMCPY(scratch, data, size);
    scratch[size] = '\n';
    std::fwrite(scratch, 1, size + 1u, file);
}

} // namespace


////////////////////////////////////////////////////////////
FmtResult fmtToErased(const FmtSinkRef              userSink,
                      const FmtSpan                 fmtStr,
                      const void* const* const      args,
                      const ErasedDispatchFn* const dispatchers,
                      const SizeT                   argCount,
                      const bool                    newline)
{
    const auto formatFn = [&](FmtSink& sink)
    {
        ZA_FMT_TRY(fmtAssembleImpl(sink, fmtStr, args, dispatchers, argCount));
        return newline ? sink.appendChar('\n') : FmtResult::Ok;
    };

    char    scratch[fmtScratchSize];
    FmtSink sink{scratch, scratch + sizeof(scratch)};

    const FmtResult result = formatFn(sink);

    if (result == FmtResult::Ok) [[likely]]
        return userSink.append(scratch, sink.size());

    if (result == FmtResult::Failed)
        return FmtResult::Failed;

    return heapFallbackLoop(userSink, formatFn);
}


////////////////////////////////////////////////////////////
FmtResult fmtArgToHeapFallback(const FmtSinkRef userSink, const void* const erasedArg, const ErasedDispatchFn dispatcher)
{
    return heapFallbackLoop(userSink, [&](FmtSink& sink) { return dispatcher(sink, erasedArg, FmtSpec{}); });
}


////////////////////////////////////////////////////////////
void fmtWriteStdout(const char* const data, const SizeT size)
{
    std::fwrite(data, 1, size, stdout);
}


////////////////////////////////////////////////////////////
void fmtWriteStdoutLine(const char* const data, const SizeT size)
{
    writeLine(stdout, data, size);
}


////////////////////////////////////////////////////////////
void fmtFlushStdout()
{
    std::fflush(stdout);
}


////////////////////////////////////////////////////////////
void fmtWriteStderr(const char* const data, const SizeT size)
{
    std::fwrite(data, 1, size, stderr);
}


////////////////////////////////////////////////////////////
void fmtWriteStderrLine(const char* const data, const SizeT size)
{
    writeLine(stderr, data, size);
}


////////////////////////////////////////////////////////////
void fmtFlushStderr()
{
    std::fflush(stderr);
}

} // namespace za::priv
