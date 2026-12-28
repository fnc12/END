#include "program_encoder.h"

#include "end_triggers/virtual_machine_version.h"

namespace etg {

    std::string ProgramEncoder::encode(const Program& program) {
        this->byteWriter = ByteWriter{};
        ByteWriter& writer = this->byteWriter;
        writer.writeText("ETGP");
        writer.writeUnsigned(virtualMachineVersion);

        this->encodeCount(program.instructions.size());
        for (const Instruction& instruction: program.instructions) {
            writer.writeByte(static_cast<std::uint8_t>(instruction.operation.index()));
            std::visit(
                [this](const auto& operation) {
                    this->encodeOperation(operation);
                },
                instruction.operation);
            writer.writeUnsigned(instruction.sourceIndex);
        }

        this->encodeCount(program.instructionSources.size());
        for (const InstructionSource& instructionSource: program.instructionSources) {
            writer.writeBoolean(instructionSource.triggerIndex.has_value());
            writer.writeUnsigned(instructionSource.triggerIndex.value_or(0));
            writer.writeText(instructionSource.linePath);
            writer.writeUnsigned(instructionSource.sourceSpan.line);
            writer.writeUnsigned(instructionSource.sourceSpan.column);
            writer.writeUnsigned(instructionSource.sourceSpan.length);
            writer.writeText(instructionSource.text);
        }

        this->encodeCount(program.textConstants.size());
        for (const TextConstant& textConstant: program.textConstants) {
            writer.writeByte(static_cast<std::uint8_t>(textConstant.textKind));
            writer.writeText(textConstant.utf8);
        }

        this->encodeCount(program.linkRequests.size());
        for (const LinkRequest& linkRequest: program.linkRequests) {
            writer.writeUnsigned(linkRequest.functionId);
            this->encodeCount(linkRequest.linkArguments.size());
            for (const LinkArgument& linkArgument: linkRequest.linkArguments) {
                writer.writeByte(static_cast<std::uint8_t>(linkArgument.value.index()));
                if (const auto* integer = std::get_if<std::int32_t>(&linkArgument.value)) {
                    writer.writeSigned(*integer);
                } else {
                    writer.writeText(std::get<std::string>(linkArgument.value));
                }
            }
        }

        this->encodeCount(program.programVariables.size());
        for (const ProgramVariable& programVariable: program.programVariables) {
            writer.writeText(programVariable.name);
            writer.writeByte(static_cast<std::uint8_t>(programVariable.valueType));
        }

        this->encodeCount(program.programTriggers.size());
        for (const ProgramTrigger& programTrigger: program.programTriggers) {
            writer.writeText(programTrigger.name);
            writer.writeBoolean(programTrigger.enabled);
            writer.writeBoolean(programTrigger.initiallyOn);
            this->encodeCount(programTrigger.triggerEvents.size());
            for (const TriggerEvent& triggerEvent: programTrigger.triggerEvents) {
                writer.writeByte(static_cast<std::uint8_t>(triggerEvent.event.index()));
                std::visit(
                    [this](const auto& event) {
                        this->encodeEvent(event);
                    },
                    triggerEvent.event);
            }
            writer.writeUnsigned(programTrigger.conditionsEntry);
            writer.writeUnsigned(programTrigger.actionsEntry);
        }

        writer.writeUnsigned(program.initializationEntry);
        writer.writeUnsigned(program.registerCount);
        return writer.bytes();
    }

    void ProgramEncoder::encodeOperation(const LoadInteger& loadInteger) {
        this->byteWriter.writeSigned(loadInteger.value);
        this->byteWriter.writeUnsigned(loadInteger.targetRegister);
    }

    void ProgramEncoder::encodeOperation(const LoadLink& loadLink) {
        this->byteWriter.writeUnsigned(loadLink.linkIndex);
        this->byteWriter.writeUnsigned(loadLink.targetRegister);
    }

    void ProgramEncoder::encodeOperation(const LoadVariable& loadVariable) {
        this->byteWriter.writeUnsigned(loadVariable.variableIndex);
        this->byteWriter.writeUnsigned(loadVariable.targetRegister);
    }

    void ProgramEncoder::encodeOperation(const StoreVariable& storeVariable) {
        this->byteWriter.writeUnsigned(storeVariable.variableIndex);
        this->byteWriter.writeUnsigned(storeVariable.sourceRegister);
    }

    void ProgramEncoder::encodeOperation(const LoadPredefinedVariable& loadPredefinedVariable) {
        this->byteWriter.writeUnsigned(loadPredefinedVariable.predefinedVariableIndex);
        this->byteWriter.writeUnsigned(loadPredefinedVariable.firstKeyRegister);
        this->byteWriter.writeUnsigned(loadPredefinedVariable.keyCount);
        this->byteWriter.writeUnsigned(loadPredefinedVariable.targetRegister);
    }

    void ProgramEncoder::encodeOperation(const StorePredefinedVariable& storePredefinedVariable) {
        this->byteWriter.writeUnsigned(storePredefinedVariable.predefinedVariableIndex);
        this->byteWriter.writeUnsigned(storePredefinedVariable.firstKeyRegister);
        this->byteWriter.writeUnsigned(storePredefinedVariable.keyCount);
        this->byteWriter.writeUnsigned(storePredefinedVariable.sourceRegister);
    }

    void ProgramEncoder::encodeOperation(const LoadEventResponse& loadEventResponse) {
        this->byteWriter.writeByte(static_cast<std::uint8_t>(loadEventResponse.responses));
        this->byteWriter.writeUnsigned(loadEventResponse.targetRegister);
    }

    void ProgramEncoder::encodeOperation(const ApplyBinaryOperator& applyBinaryOperator) {
        this->byteWriter.writeByte(static_cast<std::uint8_t>(applyBinaryOperator.binaryOperator));
        this->byteWriter.writeUnsigned(applyBinaryOperator.leftRegister);
        this->byteWriter.writeUnsigned(applyBinaryOperator.rightRegister);
        this->byteWriter.writeUnsigned(applyBinaryOperator.targetRegister);
    }

    void ProgramEncoder::encodeOperation(const ApplyUnaryOperator& applyUnaryOperator) {
        this->byteWriter.writeByte(static_cast<std::uint8_t>(applyUnaryOperator.unaryOperator));
        this->byteWriter.writeUnsigned(applyUnaryOperator.sourceRegister);
        this->byteWriter.writeUnsigned(applyUnaryOperator.targetRegister);
    }

    void ProgramEncoder::encodeOperation(const ApplyFixedOperator& applyFixedOperator) {
        this->byteWriter.writeByte(static_cast<std::uint8_t>(applyFixedOperator.binaryOperator));
        this->byteWriter.writeUnsigned(applyFixedOperator.leftRegister);
        this->byteWriter.writeUnsigned(applyFixedOperator.rightRegister);
        this->byteWriter.writeUnsigned(applyFixedOperator.targetRegister);
    }

    void ProgramEncoder::encodeOperation(const Jump& jump) {
        this->byteWriter.writeUnsigned(jump.targetInstruction);
    }

    void ProgramEncoder::encodeOperation(const JumpIfFalse& jumpIfFalse) {
        this->byteWriter.writeUnsigned(jumpIfFalse.conditionRegister);
        this->byteWriter.writeUnsigned(jumpIfFalse.targetInstruction);
    }

    void ProgramEncoder::encodeOperation(const JumpIfTrue& jumpIfTrue) {
        this->byteWriter.writeUnsigned(jumpIfTrue.conditionRegister);
        this->byteWriter.writeUnsigned(jumpIfTrue.targetInstruction);
    }

    void ProgramEncoder::encodeOperation(const CallFunction& callFunction) {
        this->byteWriter.writeUnsigned(callFunction.functionId);
        this->byteWriter.writeUnsigned(callFunction.firstArgumentRegister);
        this->byteWriter.writeUnsigned(callFunction.argumentCount);
        this->byteWriter.writeUnsigned(callFunction.targetRegister);
    }

    void ProgramEncoder::encodeOperation(const Halt&) {}

    void ProgramEncoder::encodeOperation(const Suspend& suspend) {
        this->byteWriter.writeUnsigned(suspend.secondsRegister);
    }

    void ProgramEncoder::encodeEvent(const MapInitializationEvent&) {}

    void ProgramEncoder::encodeEvent(const PeriodicEvent& periodicEvent) {
        this->byteWriter.writeUnsigned(periodicEvent.periodFrames);
    }

    void ProgramEncoder::encodeEvent(const EngineEvent& engineEvent) {
        this->byteWriter.writeUnsigned(engineEvent.functionId);
    }

    void ProgramEncoder::encodeCount(std::size_t count) {
        this->byteWriter.writeUnsigned(static_cast<std::uint32_t>(count));
    }
}
