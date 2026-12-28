#pragma once

#include "byte_writer.h"

#include "end_triggers/program.h"

#include <string>

namespace etg {

    // The layout of a program's bytes (program_writer.h): a magic "ETGP", the virtual machine version,
    // then every member of the program in declaration order. A list is its count (uint32) and its
    // items; an alternative of a variant is its index (one byte) and its fields; an optional a flag and
    // the value.
    class ProgramEncoder {
      public:
        std::string encode(const Program& program);

      private:
        ByteWriter byteWriter;

        void encodeOperation(const LoadInteger& loadInteger);

        void encodeOperation(const LoadLink& loadLink);

        void encodeOperation(const LoadVariable& loadVariable);

        void encodeOperation(const StoreVariable& storeVariable);

        void encodeOperation(const LoadPredefinedVariable& loadPredefinedVariable);

        void encodeOperation(const StorePredefinedVariable& storePredefinedVariable);

        void encodeOperation(const LoadEventResponse& loadEventResponse);

        void encodeOperation(const ApplyBinaryOperator& applyBinaryOperator);

        void encodeOperation(const ApplyUnaryOperator& applyUnaryOperator);

        void encodeOperation(const ApplyFixedOperator& applyFixedOperator);

        void encodeOperation(const Jump& jump);

        void encodeOperation(const JumpIfFalse& jumpIfFalse);

        void encodeOperation(const JumpIfTrue& jumpIfTrue);

        void encodeOperation(const CallFunction& callFunction);

        void encodeOperation(const Halt& halt);

        void encodeOperation(const Suspend& suspend);

        void encodeEvent(const MapInitializationEvent& mapInitializationEvent);

        void encodeEvent(const PeriodicEvent& periodicEvent);

        void encodeEvent(const EngineEvent& engineEvent);

        void encodeCount(std::size_t count);
    };
}
