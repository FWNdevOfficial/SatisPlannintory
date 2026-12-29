#include "simulationmachine.h"

#include <algorithm>

SimulationMachine::SimulationMachine(const SimulationMachineConfig &config)
    : m_config(config)
{
    m_config.clockPercent = std::clamp(m_config.clockPercent, 0, 25000);
    for (const auto &ingredient : m_config.inputs)
        m_state.inputBuffers.insert(ingredient.itemId, 0);
    for (const auto &ingredient : m_config.outputs)
        m_state.outputBuffers.insert(ingredient.itemId, 0);
}

void SimulationMachine::restoreState(const SimulationMachineState &state)
{
    m_state = state;
    for (const auto &ingredient : m_config.inputs)
        m_state.inputBuffers[ingredient.itemId] =
            std::clamp(m_state.inputBuffers.value(ingredient.itemId), 0,
                       std::max(1, ingredient.stackSize));
    for (const auto &ingredient : m_config.outputs)
        m_state.outputBuffers[ingredient.itemId] =
            std::clamp(m_state.outputBuffers.value(ingredient.itemId), 0,
                       std::max(1, ingredient.stackSize));
    m_state.cycleProgress = std::clamp<qint64>(
        m_state.cycleProgress, 0, std::max<qint64>(0, m_config.cycleDurationHundredthsOfTick));
    if (m_config.cycleDurationHundredthsOfTick <= 0)
        m_state.cycleRunning = false;
}

int SimulationMachine::inputCount(const QString &itemId) const
{
    return m_state.inputBuffers.value(itemId);
}

int SimulationMachine::outputCount(const QString &itemId) const
{
    return m_state.outputBuffers.value(itemId);
}

int SimulationMachine::insertInput(const QString &itemId, int count)
{
    if (count <= 0)
        return 0;

    for (const auto &ingredient : m_config.inputs) {
        if (ingredient.itemId != itemId)
            continue;
        const int current = inputCount(itemId);
        const int capacity = std::max(1, ingredient.stackSize);
        const int inserted = std::min(count, capacity - current);
        m_state.inputBuffers[itemId] = current + inserted;
        return inserted;
    }
    return 0;
}

int SimulationMachine::takeOutput(const QString &itemId, int count)
{
    if (count <= 0)
        return 0;

    for (const auto &ingredient : m_config.outputs) {
        if (ingredient.itemId != itemId)
            continue;
        const int taken = std::min(count, outputCount(itemId));
        m_state.outputBuffers[itemId] -= taken;
        return taken;
    }
    return 0;
}

bool SimulationMachine::canStartCycle() const
{
    for (const auto &ingredient : m_config.inputs) {
        if (inputCount(ingredient.itemId) < ingredient.quantity)
            return false;
    }
    return outputsHaveRoom();
}

bool SimulationMachine::outputsHaveRoom() const
{
    for (const auto &ingredient : m_config.outputs) {
        if (outputCount(ingredient.itemId) + ingredient.quantity
            > std::max(1, ingredient.stackSize))
            return false;
    }
    return true;
}

void SimulationMachine::advanceTick()
{
    if (m_config.cycleDurationHundredthsOfTick <= 0 || m_config.clockPercent <= 0)
        return;

    if (!m_state.cycleRunning) {
        if (!canStartCycle())
            return;
        for (const auto &ingredient : m_config.inputs)
            m_state.inputBuffers[ingredient.itemId] -= ingredient.quantity;
        m_state.cycleRunning = true;
        m_state.cycleProgress = 0;
    }

    m_state.cycleProgress += m_config.clockPercent;
    while (m_state.cycleRunning
           && m_state.cycleProgress >= m_config.cycleDurationHundredthsOfTick) {
        for (const auto &ingredient : m_config.outputs)
            m_state.outputBuffers[ingredient.itemId] += ingredient.quantity;
        m_state.cycleProgress -= m_config.cycleDurationHundredthsOfTick;
        m_state.cycleRunning = false;

        // Carry any fractional tick progress into the next cycle.
        if (canStartCycle()) {
            for (const auto &ingredient : m_config.inputs)
                m_state.inputBuffers[ingredient.itemId] -= ingredient.quantity;
            m_state.cycleRunning = true;
        }
    }
}
