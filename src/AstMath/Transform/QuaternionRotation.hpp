///
/// @file      QuaternionRotation.hpp
/// @brief     四元数实现的坐标系旋转
/// @details   与 MatrixRotation 接口一致，内部以单位四元数存储
/// @author    axel
/// @date      2026-12-08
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

#pragma once

#include "AstGlobal.h"
#include "AstMath/Quaternion.hpp"
#include "AstMath/Matrix.hpp"
#include "AstMath/Vector.hpp"
#include "AstMath/AngleAxis.hpp"
#include "AstMath/AttitudeConvert.hpp"


AST_NAMESPACE_BEGIN


/// @brief 坐标系旋转类（四元数实现）
/// @details 表示三维空间内的坐标系旋转，内部以单位四元数存储。
class QuaternionRotation
{
public:
    /// @brief 单位旋转
    /// @details 单位旋转是指不进行任何旋转的旋转
    /// @return 单位旋转
    static QuaternionRotation Identity();

    /// @brief 参数适配器
    /// @tparam T 适配参数类型
    template <typename T>
    class Adapter;


    /// @brief 坐标系旋转类默认构造函数
    /// @details 默认构造为单位旋转
    QuaternionRotation() = default;

    /// @brief 复制构造函数
    /// @param other 坐标系旋转对象
    QuaternionRotation(const QuaternionRotation& other) = default;

    /// @brief 构造函数
    /// @param quat 四元数
    explicit QuaternionRotation(const Quaternion& quat);

    /// @brief 从旋转矩阵构造坐标系旋转对象
    /// @param mat 旋转矩阵
    explicit QuaternionRotation(const Matrix3d& mat);

    /// @brief 从轴角构造坐标系旋转对象
    /// @param angle 旋转角度（弧度）
    /// @param axis 旋转轴
    QuaternionRotation(double angle, const Vector3d& axis);


    /// @brief 从轴角构造坐标系旋转对象
    /// @param aa 轴角
    explicit QuaternionRotation(const AngleAxis& aa);

    /// @brief 获取旋转矩阵
    /// @return 旋转矩阵
    /// @note 返回 `const` 值，`rot.matrix() = mat;` 这类写临时量的语句会编译失败；
    ///       需要写回请使用 setMatrix()。
    const Matrix3d getMatrix() const;
    const Matrix3d matrix() const;

    /// @brief 设置旋转矩阵
    /// @param mat 旋转矩阵
    void setMatrix(const Matrix3d& mat);

    /// @brief 获取四元数
    /// @return 四元数
    const Quaternion getQuaternion() const;

    /// @brief 设置四元数
    /// @param quat 四元数
    void setQuaternion(const Quaternion& quat);

    /// @brief 获取旋转轴
    /// @return 旋转轴
    Vector3d getAxis() const;

    /// @brief 获取旋转角度（弧度）
    /// @return 旋转角度（弧度）
    double getAngle() const;


    /// @brief 获取旋转轴和角度（弧度）
    /// @param axis 旋转轴
    /// @param angle 旋转角度（弧度）
    void getAngleAxis(double& angle, Vector3d& axis) const;

    
    /// @brief 设置轴角
    /// @param angle 旋转角度（弧度）
    /// @param axis 旋转轴
    void setAngleAxis(double angle, const Vector3d& axis);

    /// @brief 获取轴角
    /// @param aa 轴角
    void getAngleAxis(AngleAxis& aa) const;

    /// @brief 设置轴角
    /// @param aa 轴角
    void setAngleAxis(const AngleAxis& aa);

    /// @brief 组合下一个旋转
    /// @warning 
    /// 组合旋转是先应用当前旋转，再应用下一个旋转
    /// 这个函数会修改当前旋转对象。
    /// @param next 下一个旋转
    QuaternionRotation& compose(const QuaternionRotation& next);

    /// @brief 组合下一个旋转
    /// @warning 组合旋转是先应用当前旋转，再应用下一个旋转。
    /// @param next 下一个旋转
    /// @return 组合旋转
    QuaternionRotation composed(const QuaternionRotation& next) const;

    /// @brief 组合下一个旋转
    /// @warning 组合旋转是先应用当前旋转，再应用下一个旋转。
    /// @param next 下一个旋转
    /// @return 组合旋转
    QuaternionRotation operator*(const QuaternionRotation& next) const;
    
    /// @brief 组合下一个旋转
    /// @warning 组合旋转是先应用当前旋转，再应用下一个旋转。
    /// @param next 下一个旋转
    /// @return 组合旋转
    QuaternionRotation& operator*=(const QuaternionRotation& next);

    /// @brief 获取逆旋转
    /// @param inversed 逆旋转
    void getInverse(QuaternionRotation& inversed) const;

    /// @brief 获取逆旋转
    /// @return 逆旋转
    QuaternionRotation inverse() const;

    /// @brief 变换向量
    /// @param vector 向量
    /// @param vectorOut 变换后的向量
    void transformVector(const Vector3d& vector, Vector3d& vectorOut) const;


    /// @brief 变换向量（逆变换）
    /// @warning 注意：这里是逆变换，等价于 `inverse().transformVector(...)`;
    /// @param vector 向量
    /// @param vectorOut 变换后的向量
    void transformVectorInv(const Vector3d& vector, Vector3d& vectorOut) const;

    /// @brief 变换向量
    /// @param vector 向量
    /// @return 变换后的向量
    Vector3d transformVector(const Vector3d& vector) const;


    /// @brief 变换向量（逆变换）
    /// @param vector 向量
    /// @return 变换后的向量
    Vector3d transformVectorInv(const Vector3d& vector) const;

protected:
    Quaternion quat_{1, 0, 0, 0};
};


A_ALWAYS_INLINE QuaternionRotation QuaternionRotation::Identity()
{
    return QuaternionRotation(Quaternion::Identity());
}

A_ALWAYS_INLINE QuaternionRotation::QuaternionRotation(const Quaternion& quat)
    : quat_(quat)
{
}

A_ALWAYS_INLINE QuaternionRotation::QuaternionRotation(const Matrix3d& mat)
{
    aMatrixToQuat(mat, quat_);
}

A_ALWAYS_INLINE QuaternionRotation::QuaternionRotation(double angle, const Vector3d &axis)
    : QuaternionRotation(AngleAxis(angle, axis))
{
}

A_ALWAYS_INLINE QuaternionRotation::QuaternionRotation(const AngleAxis &aa)
{
    aAngleAxisToQuat(aa, quat_);
}

A_ALWAYS_INLINE const Matrix3d QuaternionRotation::getMatrix() const
{
    Matrix3d mtx;
    aQuatToMatrix(quat_, mtx);
    return mtx;
}

A_ALWAYS_INLINE const Matrix3d QuaternionRotation::matrix() const
{
    return getMatrix();
}

A_ALWAYS_INLINE void QuaternionRotation::setMatrix(const Matrix3d &mat)
{
    aMatrixToQuat(mat, quat_);
}

A_ALWAYS_INLINE const Quaternion QuaternionRotation::getQuaternion() const
{
    return quat_;
}

A_ALWAYS_INLINE void QuaternionRotation::setQuaternion(const Quaternion& quat)
{
    quat_ = quat;
}

A_ALWAYS_INLINE Vector3d QuaternionRotation::getAxis() const
{
    AngleAxis aa;
    aQuatToAngleAxis(quat_, aa);
    return aa.axis();
}

A_ALWAYS_INLINE double QuaternionRotation::getAngle() const
{
    AngleAxis aa;
    aQuatToAngleAxis(quat_, aa);
    return aa.angle();
}

A_ALWAYS_INLINE void QuaternionRotation::getAngleAxis(double &angle, Vector3d &axis) const
{
    AngleAxis aa;
    getAngleAxis(aa);
    axis = aa.axis();
    angle = aa.angle();
}

A_ALWAYS_INLINE void QuaternionRotation::setAngleAxis(double angle, const Vector3d &axis)
{
    setAngleAxis(AngleAxis(angle, axis));
}

A_ALWAYS_INLINE void QuaternionRotation::getAngleAxis(AngleAxis &aa) const
{
    aQuatToAngleAxis(quat_, aa);
}

A_ALWAYS_INLINE void QuaternionRotation::setAngleAxis(const AngleAxis &aa)
{
    aAngleAxisToQuat(aa, quat_);
}

A_ALWAYS_INLINE QuaternionRotation& QuaternionRotation::compose(const QuaternionRotation &next)
{
    // 矩阵实现的组合方式为 next.matrix() * matrix()。
    // aQuatToMatrix 是反向同态（M(q1*q2) == M(q2)*M(q1)），
    // 与之等价的四元数组合为 quat * next.quat
    quat_ = aQuatProduct(quat_, next.quat_);
    return *this;
}

A_ALWAYS_INLINE QuaternionRotation QuaternionRotation::composed(const QuaternionRotation &next) const
{
    return QuaternionRotation(aQuatProduct(quat_, next.quat_));
}

A_ALWAYS_INLINE QuaternionRotation QuaternionRotation::operator*(const QuaternionRotation &next) const
{
    return composed(next);
}

A_ALWAYS_INLINE QuaternionRotation &QuaternionRotation::operator*=(const QuaternionRotation &next)
{
    return compose(next);
}

A_ALWAYS_INLINE void QuaternionRotation::getInverse(QuaternionRotation &inversed) const
{
    // 单位四元数的逆即共轭，对应矩阵实现的转置
    inversed.quat_ = this->quat_.conjugate();
}

A_ALWAYS_INLINE QuaternionRotation QuaternionRotation::inverse() const
{
    QuaternionRotation retval;
    this->getInverse(retval);
    return retval;
}

A_ALWAYS_INLINE void QuaternionRotation::transformVector(const Vector3d &vector, Vector3d &vectorOut) const
{
    // aQuatToMatrix(q) * vector 等价于用 q 的共轭做向量旋转：
    // v' = v + 2w(qv×v) + 2qv×(qv×v)，其中 w 取 -q.w()
    const Vector3d& qv = quat_.vec();
    const Vector3d t = qv.cross(vector) * 2.0;
    vectorOut = vector - t * quat_.w() + qv.cross(t);
}

A_ALWAYS_INLINE void QuaternionRotation::transformVectorInv(const Vector3d &vector, Vector3d &vectorOut) const
{
    // 逆变换即用 q 本身做向量旋转，对应矩阵实现的转置乘法
    const Vector3d& qv = quat_.vec();
    const Vector3d t = qv.cross(vector) * 2.0;
    vectorOut = vector + t * quat_.w() + qv.cross(t);
}

A_ALWAYS_INLINE Vector3d QuaternionRotation::transformVector(const Vector3d& vector) const
{
    Vector3d retval;
    this->transformVector(vector, retval);
    return retval;
}

A_ALWAYS_INLINE Vector3d QuaternionRotation::transformVectorInv(const Vector3d &vector) const
{
    Vector3d retval;
    this->transformVectorInv(vector, retval);
    return retval;
}

AST_NAMESPACE_END
