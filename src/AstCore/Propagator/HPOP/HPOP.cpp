///
/// @file      HPOP.cpp
/// @brief     ~
/// @details   ~
/// @author    axel
/// @date      2026-01-16
/// @copyright 版权所有 (C) 2026-present, ast项目.
///
/// ast项目（https://github.com/space-ast/ast）
/// 本项目基于 Apache 2.0 开源许可证分发。
/// 您可在遵守许可证条款的前提下使用、修改和分发本软件。
/// 许可证全文请见：
/// 
///    http://www.apache.org/licenses/LICENSE-2.0
/// 
/// 重要须知：
/// 软件按"现有状态"提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。

#include "HPOP.hpp"
#include "HPOPEquation.hpp"
#include "AstMath/ODE.hpp"
#include "AstMath/Vector.hpp"
#include "AstMath/Matrix.hpp"
#include "AstUtil/Logger.hpp"
#include "AstCore/EventDetector.hpp"
#include "AstCore/StateMapper.hpp"
#include "AstCore/SpacecraftState.hpp"
#include "AstCore/OrbitElement.hpp"
#include "AstCore/BlockAstro.hpp"

AST_NAMESPACE_BEGIN


class HPOPStateMapper final: public StateMapper
{
public:
    HPOPStateMapper() = default;
    ~HPOPStateMapper() override = default;

    HPOPStateMapper(const HPOPStateMapper&) = default;
    HPOPStateMapper& operator=(const HPOPStateMapper&) = default;

    // ── 配置 ─────────────────────────────────────────────

    /// @brief 设置各分量在状态向量中的索引
    void setFrameAndIndices(
        Frame* frame,
        size_t idxPos, size_t idxVel, 
        size_t idxSTM=-1, size_t idxDragSens=-1, size_t idxSRPSens=-1
    )
    {
        assert(frame != nullptr);
        frame_       = frame;
        idxPos_      = idxPos;
        idxVel_      = idxVel;
        idxSTM_      = idxSTM;
        idxDragSens_ = idxDragSens;
        idxSRPSens_  = idxSRPSens;
    }

    // ── to* — 从状态向量 y 读取到类型化对象（解包） ─────

    /// @name 位置/速度基础访问
    /// @{
    void toPos(const double* y, double* pos) const
    {
        memcpy(pos, &y[idxPos_], 3 * sizeof(double));
    }
    void toVel(const double* y, double* vel) const
    {
        memcpy(vel, &y[idxVel_], 3 * sizeof(double));
    }
    /// @}

    void toState(const double* y, CartState& state) const override
    {
        toPos(y, state.position().data());
        toVel(y, state.velocity().data());
    }
    void toState(const double* y, double x, SpacecraftState& state) const override
    {
        TimePoint time;
        toTime(x, time);
        state.setStateEpoch(time);
        CartState cartState;
        toState(y, cartState);
        state.setState(cartState);
        state.setFrame(frame_);
    }

    errc_t toStateTransitionMatrix(const double* y, Matrix6d& stm) const override
    {
        if (idxSTM_ == (size_t)-1)
            return -1;
        memcpy(stm.data(), &y[idxSTM_], sizeof(Matrix6d));
        return 0;
    }
    errc_t toStateSensitivityWrtDrag(const double* y, Vector6d& sens) const override
    {
        if (idxDragSens_ == (size_t)-1)
            return -1;
        memcpy(sens.data(), &y[idxDragSens_], 6 * sizeof(double));
        return 0;
    }
    errc_t toStateSensitivityWrtSRP(const double* y, Vector6d& sens) const override
    {
        if (idxSRPSens_ == (size_t)-1)
            return -1;
        memcpy(sens.data(), &y[idxSRPSens_], 6 * sizeof(double));
        return 0;
    }

    // ── from* — 从类型化对象写入状态向量 y（打包） ─────

    /// @name 位置/速度基础访问
    /// @{
    void fromPos(const double* pos, double* y) const
    {
        memcpy(&y[idxPos_], pos, 3 * sizeof(double));
    }
    void fromVel(const double* vel, double* y) const
    {
        memcpy(&y[idxVel_], vel, 3 * sizeof(double));
    }
    /// @}

    void fromState(const CartState& state, double* y) const
    {
        fromPos(state.position().data(), y);
        fromVel(state.velocity().data(), y);
    }
    void fromState(const SpacecraftState& state, double* y, double& x) const override
    {
        TimePoint time;
        state.getStateEpoch(time);
        fromTime(time, x);
        CartState cartState;
        state.getState(cartState);
        fromState(cartState, y);
    }

    void fromStateTransitionMatrix(const Matrix6d& stm, double* y) const
    {
        memcpy(&y[idxSTM_], &stm, sizeof(Matrix6d));
    }
    void fromStateSensitivityWrtDrag(const Vector6d& sens, double* y) const
    {
        memcpy(&y[idxDragSens_], sens.data(), 6 * sizeof(double));
    }
    void fromStateSensitivityWrtSRP(const Vector6d& sens, double* y) const
    {
        memcpy(&y[idxSRPSens_], sens.data(), 6 * sizeof(double));
    }

private:
    size_t idxPos_      = 0;           ///< Pos 在状态向量中的起始索引，默认 0（基本 6-DOF 情况）
    size_t idxVel_      = 3;           ///< Vel 在状态向量中的起始索引，默认 3（基本 6-DOF 情况）
    size_t idxSTM_      = (size_t)-1;  ///< STM 在状态向量中的起始索引
    size_t idxDragSens_ = (size_t)-1;  ///< Drag 敏感度在状态向量中的起始索引
    size_t idxSRPSens_  = (size_t)-1;  ///< SRP 敏感度在状态向量中的起始索引
    Frame* frame_ = nullptr;           ///< 参考坐标系
};

HPOP::HPOP()
    : equation_(), integrator_(), stateMapper_(new HPOPStateMapper())
{

}

HPOP::~HPOP() = default;

errc_t HPOP::setForceModel(HPOPForceModel&& forcemodel)
{
    forceModel_ = std::move(forcemodel);
    equation_.reset();
    return eNoError;
}

errc_t HPOP::setForceModel(const HPOPForceModel& forcemodel)
{
    forceModel_ = forcemodel;
    equation_.reset();
    return eNoError;
}

const HPOPForceModel& HPOP::forceModel() const
{
    return forceModel_;
}

void HPOP::setSpacecraftParam(const SpacecraftParam& spacecraftParam)
{
    spacecraftParam_ = spacecraftParam;
    equation_.reset();
}

const SpacecraftParam& HPOP::spacecraftParam() const
{
    return spacecraftParam_;
}

Frame* HPOP::propagationFrame() const
{
    if (auto frame = propagationFrame_.get())
        return frame;
    if (auto body = forceModel_.centralBody())
        return body->getFrameInertial();
    return nullptr;
}

errc_t HPOP::setPropagationFrame(Frame *frame)
{
    if(!frame) return -1;
    propagationFrame_ = frame;
    equation_.reset();
    return eNoError;
}

void HPOP::setIntegrator(ODEIntegrator *integrator)
{
    if(integrator)
        integrator_ = integrator;
}

ODEIntegrator *HPOP::getIntegrator() const
{
    if(A_UNLIKELY(!integrator_)){
        // const_cast<HPOP*>
        (this)->integrator_ = new RKF78();
    }
    return integrator_;
}

errc_t HPOP::propagate(const TimePoint &startTime, TimePoint &targetTime, Vector3d &position, Vector3d &velocity)
{
    errc_t err = this->initialize();
    if (err)
        return err;
    int dim = equation_->getDimension();
    if (dim != 6){
        aError(_("方程维度不是 6"));
        return -1;
    }

    const auto& dynSys = equation_->dynamicSystem();
    const size_t idxPos = dynSys.getStateIndex(kIdentifierPos);
    const size_t idxVel = dynSys.getStateIndex(kIdentifierVel);
    if (idxPos == (size_t)-1 || idxVel == (size_t)-1) {
        aError(_("未在状态向量中找到位置或速度"));
        return -1;
    }

    stateMapperImpl()->setFrameAndIndices(propagationFrame(), idxPos, idxVel);

    array6d y;
    stateMapperImpl()->fromPos(position.data(), y.data());
    stateMapperImpl()->fromVel(velocity.data(), y.data());

    err = integrateState(startTime, targetTime, y.data());
    // 计算失败时，也会输出最后一个成功步的状态

    stateMapperImpl()->toPos(y.data(), position.data());
    stateMapperImpl()->toVel(y.data(), velocity.data());
    return err;
}

errc_t HPOP::propagate(const TimePoint &startTime, TimePoint &targetTime, CartState &state, Matrix6d &stm)
{
    errc_t err = this->initialize();
    if (err)
        return err;
    const int dim = equation_->getDimension();
    constexpr int dimexpected = 6 + 36;
    if (dim != dimexpected){
        aError(_("方程维度不是 42"));
        return -1;
    }

    const auto& dynSys = equation_->dynamicSystem();
    const size_t idxPos = dynSys.getStateIndex(kIdentifierPos);
    const size_t idxVel = dynSys.getStateIndex(kIdentifierVel);
    const size_t idxSTM = dynSys.getStateIndex(kIdentifierSTM);
    if (idxPos == (size_t)-1 || idxVel == (size_t)-1 || idxSTM == (size_t)-1) {
        aError(_("未在状态向量中找到位置、速度或状态转换矩阵"));
        return -1;
    }

    stateMapperImpl()->setFrameAndIndices(propagationFrame(), idxPos, idxVel, idxSTM);

    std::array<double, dimexpected> y;
    stateMapperImpl()->fromState(state, y.data());
    stateMapperImpl()->fromStateTransitionMatrix(stm, y.data());

    err = integrateState(startTime, targetTime, y.data());
    // 计算失败时，也会输出最后一个成功步的状态

    stateMapperImpl()->toState(y.data(), state);
    stateMapperImpl()->toStateTransitionMatrix(y.data(), stm);
    return err;
}

errc_t HPOP::propagate(const TimePoint& startTime, TimePoint& targetTime,
                       CartState& state, Matrix6d& stm,
                       Vector6d& stateSensWrtDrag, Vector6d& stateSensWrtSRP)
{
    errc_t err = this->initialize();
    if (err)
        return err;
    const int dim = equation_->getDimension();

    const auto& dynSys = equation_->dynamicSystem();

    // 通过 getStateIndex 查找各分量在状态向量中的索引，不假定排列顺序
    const size_t idxPos = dynSys.getStateIndex(kIdentifierPos);
    const size_t idxVel = dynSys.getStateIndex(kIdentifierVel);
    const size_t idxSTM = dynSys.getStateIndex(kIdentifierSTM);
    if (idxPos == (size_t)-1 || idxVel == (size_t)-1 || idxSTM == (size_t)-1) {
        aError(_("未在状态向量中找到位置、速度或状态转换矩阵"));
        return -1;
    }

    const bool hasB = forceModel().useDragSensitivity();
    const bool hasK = forceModel().useSRPSensitivity();
    const int expectedDim = 42 + (hasB ? 6 : 0) + (hasK ? 6 : 0);
    if (dim != expectedDim) {
        aError(_("维度不匹配：期望 %d，实际 %d"), expectedDim, dim);
        return -1;
    }

    size_t idxDragSens = (size_t)-1;
    size_t idxSRPSens = (size_t)-1;
    if (hasB) {
        idxDragSens = dynSys.getStateIndex(kIdentifierStateSensitivityWrtDrag);
        if (idxDragSens == (size_t)-1) {
            aError(_("未在状态向量中找到弹道系数的敏感度向量"));
            return -1;
        }
    }
    if (hasK) {
        idxSRPSens = dynSys.getStateIndex(kIdentifierStateSensitivityWrtSRP);
        if (idxSRPSens == (size_t)-1) {
            aError(_("未在状态向量中找到SRP综合参数的敏感度向量"));
            return -1;
        }
    }

    stateMapperImpl()->setFrameAndIndices(propagationFrame(), idxPos, idxVel, idxSTM, idxDragSens, idxSRPSens);

    std::vector<double> y(dim);
    stateMapperImpl()->fromState(state, y.data());
    stateMapperImpl()->fromStateTransitionMatrix(stm, y.data());
    if (hasB) {
        stateMapperImpl()->fromStateSensitivityWrtDrag(stateSensWrtDrag, y.data());
    }
    if (hasK) {
        stateMapperImpl()->fromStateSensitivityWrtSRP(stateSensWrtSRP, y.data());
    }

    err = integrateState(startTime, targetTime, y.data());
    // 计算失败时，也会输出最后一个成功步的状态

    stateMapperImpl()->toState(y.data(), state);
    stateMapperImpl()->toStateTransitionMatrix(y.data(), stm);
    if (hasB) {
        stateMapperImpl()->toStateSensitivityWrtDrag(y.data(), stateSensWrtDrag);
    }
    if (hasK) {
        stateMapperImpl()->toStateSensitivityWrtSRP(y.data(), stateSensWrtSRP);
    }

    return err;
}

errc_t HPOP::integrateState(const TimePoint& startTime, TimePoint& targetTime, double* y)
{
    equation_->setEpoch(startTime);
    stateMapperImpl()->setEpoch(startTime);
    double duration = targetTime - startTime;
    double t = 0;
    
    // 计算失败时，也会输出最后一个成功步的状态
    errc_t err = integrator_->integrate(*equation_, y, t, duration);
    if (t != duration) {
        targetTime = startTime + t;
    }
    return err;
}

errc_t HPOP::initialize()
{
    if (!integrator_){
        integrator_ = new RKF78();
    }
    if(!equation_){
        // 配置变更时 equation_ 已被置空，需要重建新方程
        equation_ = new HPOPEquation();
        return equation_->initialize(forceModel_, spacecraftParam_, propagationFrame_.get());
    }
    // 如果 equation_ 已存在，则说明配置未变更，无需重建，直接返回即可
    return eNoError;
}

StateMapper* HPOP::stateMapper() const
{
    return stateMapper_.get();
}

HPOPStateMapper* HPOP::stateMapperImpl() const
{
    return static_cast<HPOPStateMapper*>(stateMapper_.get());
}

void HPOP::addEventDetector(EventDetector* eventDetector)
{
    if(!eventDetector) return;
    this->getIntegrator()->addEventDetector(eventDetector->newODEEventDetector(stateMapper_.get()));
}

void HPOP::clearEventDetectors()
{
    this->getIntegrator()->clearEventDetectors();
}


HPOPEquation* HPOP::ensureEquation() const
{
    if(!equation_){
        equation_ = new HPOPEquation();
    }
    return equation_.get();
}

AST_NAMESPACE_END

