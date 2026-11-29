#!/usr/bin/env python3
"""
使用libclang从C++头文件中提取类型属性元信息
支持多类、多种属性类型
"""

import sys
import os
import re
from dataclasses import dataclass, field
from typing import Dict, List, Set, Optional, Tuple
from enum import Enum
from pathlib import Path

# 尝试导入clang，如果失败则使用简单版本
try:
    from clang.cindex import Index, TranslationUnit, Cursor, CursorKind, TypeKind
except ImportError:
    print("警告: libclang 不可用")
    print("安装: pip install clang")

class PropertyType(Enum):
    """属性类型枚举"""
    DOUBLE = "Double"
    INT = "Int"
    BOOL = "Bool"
    STRING = "String"
    OBJECT = "Object"
    OBJECT_LIST = "ObjectList"
    UNKNOWN = "Unknown"

class PropertyInfo:
    """属性信息"""
    
    def __init__(self, name, original_name, type_name, property_type):
        self.name = name                    # 属性名（去掉m_前缀）
        self.original_name = original_name  # 原始成员名
        self.type_name = type_name          # C++类型名
        self.property_type = property_type  # 属性类型
        self.getter = None                  # getter函数名
        self.setter = None                  # setter函数名
        self.is_readonly = False            # 是否只读
        self.item_getter = None             # 对象列表：按索引获取元素的函数名
        self.replacer = None                # 对象列表：批量替换元素的函数名
        self.element_type = None            # 对象列表：元素类型名


    def __repr__(self):
        return (f"PropertyInfo(name={self.name}, cpp_type={self.type_name}, "
                f"prop_type={self.property_type}, getter={self.getter}, setter={self.setter})")

class ClassInfo:
    """类信息"""
    def __init__(self, name, file_path):
        self.name: str = name
        self.file_path:Optional[str] = file_path
        self.parent: Optional[str] = None  # 父类名称
        self.properties: Dict[str, PropertyInfo] = {}
        self.desc: Optional[str] = None  # 类的描述（从@brief提取）

    def add_property(self, prop: PropertyInfo):
        """添加属性"""
        # 存储时使用小写键，实现不区分大小写
        self.properties[prop.name.lower()] = prop
    
    def get_property(self, name: str) -> Optional[PropertyInfo]:
        """获取属性"""
        # 查找时使用小写键，实现不区分大小写
        return self.properties.get(name.lower())

class TypeMapper:
    """类型映射器"""
    
    # 类型映射：C++类型 -> 属性类型
    TYPE_MAPPING = {
        # double类型
        'double': PropertyType.DOUBLE,
        'length_d': PropertyType.DOUBLE,
        'mass_d': PropertyType.DOUBLE,
        'time_d': PropertyType.DOUBLE,
        'area_d': PropertyType.DOUBLE,
        'speed_d': PropertyType.DOUBLE,
        'force_d': PropertyType.DOUBLE,
        'energy_d': PropertyType.DOUBLE,
        'power_d': PropertyType.DOUBLE,
        'angle_d': PropertyType.DOUBLE,
        'angvel_d': PropertyType.DOUBLE,
        'temperature_d': PropertyType.DOUBLE,
        'density_d': PropertyType.DOUBLE,
        'pressure_d': PropertyType.DOUBLE,
        'float': PropertyType.DOUBLE,
        
        # int类型
        'int': PropertyType.INT,
        'errc_t': PropertyType.INT,
        'int32_t': PropertyType.INT,
        'int64_t': PropertyType.INT,
        'uint32_t': PropertyType.INT,
        'uint64_t': PropertyType.INT,
        'short': PropertyType.INT,
        'long': PropertyType.INT,
        
        # bool类型
        'bool': PropertyType.BOOL,
        'boolean': PropertyType.BOOL,
        
        # string类型
        'std::string': PropertyType.STRING,
        'string': PropertyType.STRING,
        'std::wstring': PropertyType.STRING,
        'wstring': PropertyType.STRING,
        'const char*': PropertyType.STRING,
        'char*': PropertyType.STRING,
    }
    
    @classmethod
    def strip_qualifiers(cls, cpp_type: str) -> str:
        """去掉 const 修饰符以及指针/引用符号，得到基础类型名"""
        cpp_type = cpp_type.strip()

        if cpp_type.startswith('const '):
            cpp_type = cpp_type[6:]
        if cpp_type.endswith(' const'):
            cpp_type = cpp_type[:-6]

        return cpp_type.replace('&', '').replace('*', '').strip()

    @classmethod
    def map_type(cls, cpp_type: str) -> PropertyType:
        """映射C++类型到属性类型"""
        # 检查是否是对象类型（有指针，或包含::，或包含ScopedPtr）
        has_pointer = '*' in cpp_type

        # 清理类型字符串
        cpp_type = cls.strip_qualifiers(cpp_type)
        
        # 查找映射
        if cpp_type in cls.TYPE_MAPPING:
            return cls.TYPE_MAPPING[cpp_type]
        
        if has_pointer or '::' in cpp_type or 'ScopedPtr' in cpp_type:
            return PropertyType.OBJECT
        
        # 默认返回UNKNOWN
        return PropertyType.UNKNOWN
    
    @classmethod
    def get_property_function(cls, prop_type: PropertyType) -> str:
        """获取属性创建函数名"""
        mapping = {
            PropertyType.DOUBLE: "aNewPropertyDouble",
            PropertyType.INT: "aNewPropertyInt",
            PropertyType.BOOL: "aNewPropertyBool",
            PropertyType.STRING: "aNewPropertyString",
            PropertyType.OBJECT: "aNewPropertyObject",
            PropertyType.UNKNOWN: "aNewProperty"  # 默认
        }
        return mapping.get(prop_type, "aNewProperty")

class BaseHeaderAnalyzer:
    """头文件分析器基类"""
    
    def __init__(self, header_files: List[str], target_classes: Optional[List[str]] = None):
        self.header_files = [Path(f).resolve() for f in header_files]
        self.target_classes = set(target_classes) if target_classes else None
        self.classes: Dict[str, ClassInfo] = {}
        
    def analyze(self) -> bool:
        """执行分析（子类实现）"""
        raise NotImplementedError
    
    def generate_code(self) -> str:
        """生成初始化代码"""
        code = []
        
        for class_name, class_info in self.classes.items():
            if self.target_classes and class_name not in self.target_classes:
                continue
            
            class_code = self._generate_class_init(class_info)
            code.append(class_code)
        
        return "\n\n".join(code)
    
    def add_ast_properties_macros(self):
        """自动为每个类添加AST_PROPERT宏（先删除所有现有的，再重新添加）"""
        for header_file in self.header_files:
            content = header_file.read_text(encoding='utf-8')
            
            for class_name, class_info in self.classes.items():
                if self.target_classes and class_name not in self.target_classes:
                    continue
                
                # 查找AST_OBJECT宏
                object_pattern = rf'AST_OBJECT\({class_name}\)'
                object_match = re.search(object_pattern, content, re.MULTILINE)
                if not object_match:
                    continue
                
                # 收集当前属性名
                current_props = []
                for prop in class_info.properties.values():
                    current_props.append(prop.name)
                
                if not current_props:
                    continue
                
                # 生成新的AST_PROPERT宏
                prop_macros = []
                for prop_name in current_props:
                    prop_macros.append(f'    AST_PROPERT({prop_name})')
                
                # 找到AST_OBJECT宏的位置
                object_end = object_match.end()
                
                # 找到第一个非AST_PROPERT宏的位置
                lines = content[object_end:].split('\n')
                non_prop_line = 0
                for i, line in enumerate(lines):
                    if line.strip() and not line.strip().startswith('AST_PROPERT('):
                        non_prop_line = i
                        break
                
                # 计算非AST_PROPERT宏的位置
                non_prop_pos = object_end
                for i in range(non_prop_line):
                    non_prop_pos += len(lines[i]) + 1
                
                # 构建新内容
                new_content = content[:object_end] + '\n' + '\n'.join(prop_macros) + '\n' + content[non_prop_pos:]
                
                # 写回文件
                header_file.write_text(new_content, encoding='utf-8')
                print(f"已为类 {class_name} 重新生成AST_PROPERT宏")
    
    def _generate_class_init(self, class_info: ClassInfo) -> str:
        """生成单个类的初始化代码"""
        lines = []
        lines.append("AST_NAMESPACE_BEGIN")
        lines.append("")
        lines.append(f"Class {class_info.name}::staticType;")
        lines.append("")
        # StaticType()/getType() 在 AST_OBJECT 宏中只做声明，定义放到 cpp 中，避免每个包含头文件的翻译单元都生成一份
        lines.append(f"Class* {class_info.name}::StaticType()")
        lines.append("{")
        lines.append("    return &staticType;")
        lines.append("}")
        lines.append("")
        lines.append(f"Class* {class_info.name}::getType() const")
        lines.append("{")
        lines.append("    return &staticType;")
        lines.append("}")
        lines.append("")
        lines.append(f"static bool {class_info.name}_ClassInited = ({class_info.name}::ClassInit(&{class_info.name}::staticType), true);")
        lines.append("")
        lines.append(f"void {class_info.name}::ClassInit(Class* cls)")
        lines.append("{")
        
        lines.append("")  # 空行
        lines.append(f"    cls->setName(NC_(\"Class\", \"{class_info.name}\"));")
        if class_info.desc:
            lines.append(f'    cls->setDesc(u8R"({class_info.desc})");')
        lines.append(f"    cls->addToRegistry();")
        if class_info.parent:
            lines.append(f"    cls->setParent<{class_info.parent}>();")
        else:
            lines.append("    cls->setParent(nullptr);")
        lines.append(f"    cls->setConstructor<{class_info.name}>();")
        # 检查是否有 Resolve 方法
        if hasattr(class_info, 'has_resolve') and class_info.has_resolve:
            lines.append(f"    cls->setResolve<{class_info.name}>();")
        # lines.append(f"    cls->setResolve<{class_info.name}>();")
        
        lines.append("")  # 空行
        
        # 生成addProperty调用
        for _, prop_info in class_info.properties.items():
            prop_name = prop_info.name  # 使用原始属性名
            if prop_info.property_type == PropertyType.OBJECT_LIST:
                # 对象列表类型
                lines.append(f'    cls->addProperty("{prop_name}", aNewPropertyObjectList<{class_info.name}, {prop_info.element_type}, &{class_info.name}::{prop_info.getter}, &{class_info.name}::{prop_info.item_getter}, &{class_info.name}::{prop_info.replacer}>());')
            elif prop_info.type_name in ['length_d', 'mass_d', 'time_d', 'area_d', 'speed_d', 'force_d', 'energy_d', 'power_d', 'angle_d', 'angvel_d', 'temperature_d', 'density_d', 'pressure_d']:
                # 量纲类型
                dimension_map = {
                    'length_d': 'Dimension::Length()',
                    'mass_d': 'Dimension::Mass()',
                    'time_d': 'Dimension::Time()',
                    'area_d': 'Dimension::Area()',
                    'speed_d': 'Dimension::Speed()',
                    'force_d': 'Dimension::Force()',
                    'energy_d': 'Dimension::Energy()',
                    'power_d': 'Dimension::Power()',
                    'angle_d': 'Dimension::Angle()',
                    'angvel_d': 'Dimension::AngularVelocity()',
                    'temperature_d': 'Dimension::Temperature()',
                    'density_d': 'Dimension::Density()',
                    'pressure_d': 'Dimension::Pressure()'
                }
                dimension = dimension_map.get(prop_info.type_name, 'Dimension::None()')
                if prop_info.getter and prop_info.setter:
                    lines.append(f'    cls->addProperty("{prop_name}", aNewPropertyQuantity<{class_info.name}, &{class_info.name}::{prop_info.getter}, &{class_info.name}::{prop_info.setter}>({dimension}));')
                elif prop_info.getter:
                    lines.append(f'    cls->addProperty("{prop_name}", aNewPropertyQuantity<{class_info.name}, &{class_info.name}::{prop_info.getter}>({dimension}));')
                else:
                    lines.append(f'    cls->addProperty("{prop_name}", aNewPropertyQuantityMem<{class_info.name}, &{class_info.name}::{prop_info.original_name}>({dimension}));')
            elif prop_info.property_type == PropertyType.OBJECT:
                # 对象类型
                prop_func = TypeMapper.get_property_function(prop_info.property_type)
                # 提取对象类型名（去掉指针和引用）
                object_type = TypeMapper.strip_qualifiers(prop_info.type_name)
                
                if prop_info.getter and prop_info.setter:
                    lines.append(f'    cls->addProperty("{prop_name}", {prop_func}<{class_info.name}, {object_type}, &{class_info.name}::{prop_info.getter}, &{class_info.name}::{prop_info.setter}>());')
                elif prop_info.getter:
                    lines.append(f'    cls->addProperty("{prop_name}", {prop_func}<{class_info.name}, {object_type}, &{class_info.name}::{prop_info.getter}>());')
            else:
                # 普通类型
                prop_func = TypeMapper.get_property_function(prop_info.property_type)
                if prop_info.property_type == PropertyType.UNKNOWN:
                    # 值类型属性目前只支持 bool/int/double/std::string/量纲，其它类型无法创建属性，跳过
                    print(f"警告: 跳过属性 {class_info.name}::{prop_name}（不支持的值类型 {prop_info.type_name}）")
                    continue
                if prop_info.getter and prop_info.setter:
                    lines.append(f'    cls->addProperty("{prop_name}", {prop_func}<{class_info.name}, &{class_info.name}::{prop_info.getter}, &{class_info.name}::{prop_info.setter}>());')
                elif prop_info.getter:
                    lines.append(f'    cls->addProperty("{prop_name}", {prop_func}<{class_info.name}, &{class_info.name}::{prop_info.getter}>());')
                elif prop_info.setter:
                    lines.append(f'    cls->addProperty("{prop_name}", {prop_func}<{class_info.name}, nullptr, &{class_info.name}::{prop_info.setter}>());')
                else:
                    # lines.append(f"    constexpr auto member_{prop_name} = &{class_info.name}::{prop_info.original_name};")
                    # lines.append(f'    cls->addProperty("{prop_name}", {prop_func}<{class_info.name}, member_{prop_name}>());')
                    lines.append(f'    cls->addProperty("{prop_name}", {prop_func}Mem<{class_info.name}, &{class_info.name}::{prop_info.original_name}>());')
        
        lines.append("}")
        lines.append("")
        lines.append("AST_NAMESPACE_END")
        
        return "\n".join(lines)
    
    def print_summary(self):
        """打印分析摘要"""
        print(f"分析完成:")
        print(f"头文件: {[str(f) for f in self.header_files]}")
        print(f"目标类: {self.target_classes or '所有类'}")
        print(f"找到的类: {len(self.classes)}")
        
        for class_name, class_info in self.classes.items():
            if self.target_classes and class_name not in self.target_classes:
                continue
            
            print(f"\n类: {class_name}")
            print(f"父类: {class_info.parent or '无'}")
            print(f"属性数量: {len(class_info.properties)}")
            
            for _, prop_info in class_info.properties.items():
                prop_name = prop_info.name  # 使用原始属性名
                print(f"  - {prop_name}: {prop_info.type_name} -> {prop_info.property_type.value}")
                if prop_info.getter:
                    print(f"    getter: {prop_info.getter}")
                if prop_info.setter:
                    print(f"    setter: {prop_info.setter}")

class ClangHeaderAnalyzer(BaseHeaderAnalyzer):
    """使用libclang的头文件分析器"""
    
    def __init__(self, header_files: List[str], target_classes: Optional[List[str]] = None):
        super().__init__(header_files, target_classes)
        self.index = Index.create()
        self.translation_units: Dict[str, TranslationUnit] = {}
        self.typedefs: Dict[str, str] = {}  # 存储typedef映射
        
    def parse_files(self) -> bool:
        """解析所有头文件"""
        for header_file in self.header_files:
            if not header_file.exists():
                print(f"错误: 文件不存在: {header_file}")
                return False
            
            try:
                # 解析头文件
                args = [
                    '-x', 'c++',
                    # 仅用于解析，标准取高一些：新版 MSVC STL 头文件在 C++11 下无法解析
                    '-std=c++17',
                    # 新版 MSVC STL 会按 __clang_major__ 做版本检查，libclang 通常更旧
                    '-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH',
                    '-DAST_PROPERTIES_MARK=struct __properties_begin__;',
                    '-Iinclude',  # 包含当前目录
                    '-I' + str(header_file.parent),  # 包含头文件所在目录
                ]
                
                tu = self.index.parse(
                    str(header_file),
                    args=args,
                    # options=TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD |  TranslationUnit.PARSE_INCOMPLETE
                )
                
                self.translation_units[str(header_file)] = tu
                
            except Exception as e:
                print(f"解析文件 {header_file} 时出错: {e}")
                return False
        
        return True
    
    
    def extract_classes(self):
        """提取所有类信息"""
        for file_path, tu in self.translation_units.items():
            self._extract_classes_from_cursor(tu.cursor, file_path)
    
    def _extract_classes_from_cursor(self, cursor: Cursor, file_path: str):
        """从游标中提取类信息"""
        # 提取typedef
        if cursor.location.file:
            path = Path(cursor.location.file.name).resolve()
            if not path in self.header_files:
                return
        
        # 检查是否是类声明
        if cursor.kind in [CursorKind.CLASS_DECL, CursorKind.STRUCT_DECL]:
            class_name = cursor.spelling
            
            # 检查是否是前置声明
            has_body = False
            for child in cursor.get_children():
                if child.kind in [CursorKind.CXX_ACCESS_SPEC_DECL, CursorKind.FIELD_DECL, CursorKind.CXX_METHOD, CursorKind.CXX_BASE_SPECIFIER]:
                    has_body = True
                    break
            
            # 只处理具有完整定义的类
            if not has_body:
                return
            
            # 如果指定了目标类，只处理目标类
            if self.target_classes and class_name not in self.target_classes:
                return
            
            # 创建类信息
            if class_name:
                if class_name in self.classes:
                    class_info = self.classes[class_name]                
                else:
                    class_info = ClassInfo(name=class_name, file_path=file_path)
                    self.classes[class_name] = class_info
                
                # 提取类的描述（从Doxygen注释的@brief中提取）
                class_info.desc = self._extract_class_brief(cursor)
                
                # 提取父类信息
                for child in cursor.get_children():
                    if child.kind == CursorKind.CXX_BASE_SPECIFIER:
                        base_class_name = child.type.spelling
                        if base_class_name:
                            class_info.parent = base_class_name
                            break
                
                # 分析类的属性
                self._analyze_class_properties(class_info, cursor)
        else:
            # 递归遍历子节点
            for child in cursor.get_children():
                self._extract_classes_from_cursor(child, file_path)
    
    def _analyze_class_properties(self, class_info: ClassInfo, cursor: Cursor):
        """分析类的属性"""

        found_mark = False
        in_property_area = False
        class_info.has_resolve = False
        property_children: List[Cursor] = []

        def process_child(child: Cursor):
            nonlocal in_property_area, found_mark

            # 检查是否是属性标记
            if child.kind == CursorKind.STRUCT_DECL and child.spelling == '__properties_begin__':
                found_mark = True
                return

            # 处理访问说明符
            if child.kind == CursorKind.CXX_ACCESS_SPEC_DECL:
                if found_mark:
                    in_property_area = True
                    found_mark = False
                else:
                    in_property_area = False

            # 检查是否是 Resolve 静态方法
            if child.kind == CursorKind.CXX_METHOD:
                method_name = child.spelling
                if method_name == 'Resolve' and child.is_static_method():
                    class_info.has_resolve = True

            # 如果在属性区域，先收集起来，稍后统一处理
            if in_property_area:
                property_children.append(child)

        # 遍历类的所有子节点
        for child in cursor.get_children():
            process_child(child)

        # 先识别对象列表属性的三件套，避免 getXxxSize 被当成普通 getter
        consumed = self._process_object_list_properties(property_children, class_info)

        for child in property_children:
            if child.spelling in consumed:
                continue

            # 处理成员变量
            if child.kind == CursorKind.FIELD_DECL:
                self._process_member_variable(child, class_info)

            # 处理成员函数
            elif child.kind == CursorKind.CXX_METHOD:
                self._process_member_function(child, class_info)

    def _process_object_list_properties(self, children: List[Cursor], class_info: ClassInfo) -> Set[str]:
        """识别对象列表属性的三件套
        @details 约定为：
            - `size_t getXxxSize() const`
            - `errc_t getXxxItem(size_t index, ElementType*& item) const`
            - `errc_t replaceXxx(size_t pos, size_t count, Span<ElementType*> items)`
        @return 已被识别为对象列表属性的成员函数名集合
        """
        methods = {}
        for child in children:
            if child.kind == CursorKind.CXX_METHOD and child.spelling not in methods:
                methods[child.spelling] = child

        consumed: Set[str] = set()
        for method_name, size_cursor in methods.items():
            match = re.fullmatch(r'get(\w+)Size', method_name)
            if not match:
                continue
            prop_name = match.group(1)
            if not self._is_object_list_size_getter(size_cursor):
                continue

            item_cursor = methods.get(f'get{prop_name}Item')
            replace_cursor = methods.get(f'replace{prop_name}')
            if item_cursor is None or replace_cursor is None:
                print(f"对象列表属性 {prop_name} 缺少 get{prop_name}Item/replace{prop_name}，skip it")
                continue

            element_type = self._get_object_list_element_type(item_cursor, replace_cursor)
            if element_type is None:
                print(f"对象列表属性 {prop_name} 的函数签名无效，skip it")
                continue

            prop_info = PropertyInfo(
                name=prop_name,
                original_name=prop_name,
                type_name=element_type,
                property_type=PropertyType.OBJECT_LIST
            )
            prop_info.getter = method_name
            prop_info.item_getter = item_cursor.spelling
            prop_info.replacer = replace_cursor.spelling
            prop_info.element_type = element_type
            class_info.add_property(prop_info)
            consumed.update([method_name, item_cursor.spelling, replace_cursor.spelling])

        return consumed

    def _is_object_list_size_getter(self, cursor: Cursor) -> bool:
        """判断是否是对象列表的大小获取函数"""
        return cursor.is_const_method() and len(list(cursor.get_arguments())) == 0

    @staticmethod
    def _clean_pointer_type(type_spelling: str) -> str:
        """去掉类型名中的 const、指针和引用修饰符"""
        type_name = type_spelling.replace('const', '').replace('&', '').replace('*', '')
        type_name = type_name.replace('class ', '').replace('struct ', '')
        return type_name.strip()

    def _get_object_list_element_type(self, item_cursor: Cursor, replace_cursor: Cursor) -> Optional[str]:
        """从 getXxxItem / replaceXxx 的签名中提取元素类型"""
        # errc_t getXxxItem(size_t index, ElementType*& item) const
        if not item_cursor.is_const_method():
            return None
        item_args = list(item_cursor.get_arguments())
        if len(item_args) != 2 or '*' not in item_args[1].type.spelling:
            return None
        element_type = self._clean_pointer_type(item_args[1].type.spelling)
        if not element_type:
            return None

        # errc_t replaceXxx(size_t pos, size_t count, Span<ElementType*> items)
        replace_args = list(replace_cursor.get_arguments())
        if len(replace_args) != 3:
            return None
        span_match = re.search(r'Span\s*<\s*(.+?)\s*>', replace_args[2].type.spelling)
        if not span_match:
            return None
        span_element_type = self._clean_pointer_type(span_match.group(1))
        if span_element_type != element_type:
            print(f"对象列表元素类型不一致：{element_type} vs {span_element_type}")
            return None

        return element_type
    
    def _process_member_variable(self, cursor: Cursor, class_info: ClassInfo):
        """处理成员变量"""
        var_name = cursor.spelling
        type_name = self._get_type_name(cursor)
        
        # 去掉m_前缀和末尾的下划线
        prop_name = var_name[2:] if var_name.startswith('m_') else var_name
        # 去掉末尾的下划线
        if prop_name.endswith('_'):
            prop_name = prop_name[:-1]
        
        # 映射类型
        prop_type = TypeMapper.map_type(type_name)
        
        # 创建属性信息
        prop_info = PropertyInfo(
            name=prop_name,
            original_name=var_name,
            type_name=type_name,
            property_type=prop_type
        )
        
        class_info.add_property(prop_info)
    
    def _process_member_function(self, cursor: Cursor, class_info: ClassInfo):
        """处理成员函数"""
        method_name = cursor.spelling
        
        # 检查是否是getter
        if self._is_getter(cursor):
            prop_name = self._get_property_name_from_getter(method_name)
            return_type = self._get_type_name(cursor, is_return_type=True)
            
            # 映射类型
            prop_type = TypeMapper.map_type(return_type)
            
            # 获取或创建属性信息
            prop_info = class_info.get_property(prop_name)
            if not prop_info:
                prop_info = PropertyInfo(
                    name=prop_name,
                    original_name=prop_name,
                    type_name=return_type,
                    property_type=prop_type
                )
                class_info.add_property(prop_info)
            
            prop_info.getter = method_name
            prop_info.is_readonly = True  # 默认只读，除非找到setter
        
        # 检查是否是setter
        elif self._is_setter(cursor):
            prop_name = self._get_property_name_from_setter(method_name)
            
            # 获取参数类型
            args = list(cursor.get_arguments())
            if args:
                param_type = self._get_type_name(args[0])
                
                # 映射类型
                prop_type = TypeMapper.map_type(param_type)
                
                # 获取或创建属性信息
                prop_info = class_info.get_property(prop_name)
                if not prop_info:
                    prop_info = PropertyInfo(
                        name=prop_name,
                        original_name=prop_name,
                        type_name=param_type,
                        property_type=prop_type
                    )
                    class_info.add_property(prop_info)
                
                prop_info.setter = method_name
                prop_info.is_readonly = False
        else:
            print(f"member function {method_name} is not valid, skip it")
            # raise Exception("member function is not valid")
    
    def _get_type_name(self, cursor: Cursor, is_return_type: bool = False) -> str:
        """获取类型名"""
        try:
            if is_return_type:
                type_obj = cursor.result_type
            else:
                type_obj = cursor.type
            
            # 直接返回原始类型名，不使用规范类型
            # 这样可以保持 length_d、time_d 等类型名
            type_name = type_obj.spelling
            return type_name
        except:
            return "unknown"
    
    def _is_getter(self, cursor: Cursor) -> bool:
        """判断是否是getter函数"""
        if cursor.kind != CursorKind.CXX_METHOD:
            return False
        
        # 检查是否是const成员函数
        if not cursor.is_const_method():
            return False
        
        # 参数
        params = []
        for child in cursor.get_children():
            if child.kind == CursorKind.PARM_DECL:
                params.append(f"{child.spelling}: {child.type.spelling}")

        # 检查参数个数为0
        if len(params) != 0:
            return False
        
        # 检查函数名模式
        method_name = cursor.spelling
        if method_name.startswith('get'):
            return True
        
        # 简单的getter（没有set前缀）
        if not method_name.startswith('set'):
            return True
        
        return False
    
    def _is_setter(self, cursor: Cursor) -> bool:
        """判断是否是setter函数"""
        if cursor.kind != CursorKind.CXX_METHOD:
            return False
        # 参数
        params = []
        for child in cursor.get_children():
            if child.kind == CursorKind.PARM_DECL:
                params.append(f"{child.spelling}: {child.type.spelling}")

        # 检查参数个数为1
        if len(params) != 1:
            return False
        
        # 检查函数名模式
        method_name = cursor.spelling
        if method_name.startswith('set'):
            return True
        
        return False
    
    def _get_property_name_from_getter(self, getter_name: str) -> str:
        """从getter函数名提取属性名"""
        if getter_name.startswith('get'):
            return getter_name[3:]
        
        return getter_name
    
    def _get_property_name_from_setter(self, setter_name: str) -> str:
        """从setter函数名提取属性名"""
        if setter_name.startswith('set'):
            return setter_name[3:]
        
        return setter_name
    
    def _extract_class_brief(self, cursor: Cursor) -> Optional[str]:
        """从类的Doxygen注释中提取@brief内容"""
        try:
            # 获取cursor的注释
            brief = cursor.brief_comment
            if brief == "@{":
                return None
            return brief
        except Exception as e:
            print(f"提取类描述时出错: {e}")
            return None
    
    def analyze(self) -> bool:
        """执行完整分析"""
        if not self.parse_files():
            return False
        
        self.extract_classes()
        return len(self.classes) > 0

def test():
    header_files = [r"E:/0-codes/ast/scripts/reflect/test.hpp"]
    analyzer = ClangHeaderAnalyzer(header_files, [])
    
    # 执行分析
    print(f"分析 {len(header_files)} 个头文件...")
    if not analyzer.analyze():
        print("分析失败")
        sys.exit(1)
    
    # 打印摘要
    analyzer.print_summary()
    
    # 生成代码
    code = analyzer.generate_code()
    
    print(code)

def parse_args():
    """解析命令行参数"""
    import argparse
    
    parser = argparse.ArgumentParser(
        description='从C++头文件中提取类型属性元信息',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
示例:
  %(prog)s headers/test.h
  %(prog)s headers/*.h -c Test,AnotherClass
  %(prog)s headers/ -r -c Test -o output.cpp
  %(prog)s src/ -r --ast-object -o output.cpp
        """
    )
    
    parser.add_argument('input', nargs='+', help='输入头文件或目录')
    parser.add_argument('-c', '--classes', help='要分析的类名（逗号分隔，如：Test,AnotherClass）')
    parser.add_argument('-o', '--output', help='输出文件（默认为stdout）')
    parser.add_argument('-r', '--recursive', action='store_true', help='递归查找头文件')
    parser.add_argument('--simple', action='store_true', help='使用简化版本（即使libclang可用）')
    parser.add_argument('--add-typedefs', action='store_true', 
                       help='在输出中添加typedef映射（用于调试）')
    parser.add_argument('--ast-object', action='store_true', default=True,
                       help='自动检测并解析带有AST_OBJECT宏的类，无需指定类名')
    parser.add_argument('--no-ast-object', action='store_false', dest='ast_object',
                    help='禁用自动解析')
    return parser.parse_args()

def has_ast_object_macro(file_path: Path) -> bool:
    """检查头文件中是否包含AST_OBJECT宏"""
    try:
        content = file_path.read_text(encoding='utf-8')
        return 'AST_OBJECT(' in content
    except Exception as e:
        print(f"读取文件 {file_path} 时出错: {e}")
        return False

def extract_classes_with_ast_object(file_path: Path) -> List[str]:
    """从文件中提取所有带有AST_OBJECT宏的类名"""
    classes = []
    try:
        content = file_path.read_text(encoding='utf-8')
        # 匹配 AST_OBJECT(ClassName) 模式
        pattern = r'AST_OBJECT\(\s*(\w+)\s*\)'
        matches = re.findall(pattern, content)
        classes.extend(matches)
    except Exception as e:
        print(f"读取文件 {file_path} 时出错: {e}")
    return classes

def collect_header_files(input_paths, recursive, require_ast_object=False):
    """收集头文件"""
    header_files = []
    for input_path in input_paths:
        path = Path(input_path)
        
        if path.is_file():
            if path.suffix in ['.h', '.hpp', '.hh', '.hxx']:
                # 如果要求必须包含AST_OBJECT宏
                if require_ast_object and not has_ast_object_macro(path):
                    continue
                header_files.append(path)
        elif path.is_dir():
            if recursive:
                pattern = '**/*.[hH][pPpP]*'
            else:
                pattern = '*.[hH][pPpP]*'
            
            for header in path.glob(pattern):
                if header.is_file():
                    # 如果要求必须包含AST_OBJECT宏
                    if require_ast_object and not has_ast_object_macro(header):
                        continue
                    header_files.append(header)
    
    if not header_files:
        print("错误: 未找到头文件")
        sys.exit(1)
    
    return header_files

def parse_target_classes(classes_arg):
    """解析目标类名列表"""
    if not classes_arg:
        return None
    
    target_classes = [c.strip() for c in classes_arg.split(',')]
    print(f"目标类: {target_classes}")
    return target_classes

def run_analysis(header_files, target_classes):
    """执行分析"""
    analyzer = ClangHeaderAnalyzer(header_files, target_classes)
    
    print(f"分析 {len(header_files)} 个头文件...")
    if not analyzer.analyze():
        print("分析失败")
        sys.exit(1)
    
    analyzer.print_summary()
    return analyzer

def generate_code(analyzer, add_typedefs):
    """生成代码"""
    code = analyzer.generate_code()
    
    # 添加typedef映射（调试用）
    if add_typedefs and hasattr(analyzer, 'typedefs'):
        typedef_code = "\n\n// typedef映射:\n"
        for typedef, actual in analyzer.typedefs.items():
            typedef_code += f"//   {typedef} -> {actual}\n"
        code = typedef_code + code
    
    return code

def output_results(code, output_file, header_files):
    """输出结果"""
    if output_file:
        output_path = Path(output_file)
        output_path.parent.mkdir(parents=True, exist_ok=True)
        
        # 使用第一个头文件作为包含文件
        if header_files:
            header_file = Path(header_files[0]).name
        else:
            # 从输出文件名推导头文件名（去掉.rtti部分）
            header_file = output_path.stem.replace('.rtti', '') + ".hpp"
        
        with open(output_path, 'w', encoding='utf-8') as f:
            f.write(f"#include \"{header_file}\"\n\n")
            f.write("// 自动生成的属性初始化代码\n")
            f.write("// 警告: 不要手动修改此文件\n\n")
            f.write(code)
        
        print(f"\n代码已生成到: {output_file}")
    else:
        print("\n生成的代码:")
        print("=" * 80)
        print(code)
        print("=" * 80)


def run(input_paths, classes=None, output=None, recursive=False, add_typedefs=False, ast_object=False):
    """调试运行函数
    
    直接调用此函数进行调试，而不需要通过命令行参数
    
    Args:
        input_paths: 输入头文件或目录列表
        classes: 要分析的类名（逗号分隔，如："Test,AnotherClass"）
        output: 输出文件路径
        recursive: 是否递归查找头文件
        add_typedefs: 是否添加typedef映射（用于调试）
        ast_object: 是否自动检测带有AST_OBJECT宏的类
    """
    # 收集头文件（如果指定了ast_object，则只收集包含AST_OBJECT宏的文件）
    header_files = collect_header_files(input_paths, recursive, require_ast_object=ast_object)
    
    # 如果指定了ast_object，自动从文件中提取类名
    target_classes = None
    if ast_object:
        target_classes = []
        for header_file in header_files:
            classes_in_file = extract_classes_with_ast_object(header_file)
            target_classes.extend(classes_in_file)
        if target_classes:
            print(f"自动检测到带有AST_OBJECT宏的类: {target_classes}")
        else:
            print("警告: 未找到带有AST_OBJECT宏的类")
    else:
        target_classes = parse_target_classes(classes)
    
    # 执行分析
    analyzer = run_analysis(header_files, target_classes)
    
    # 为类添加AST_PROPERT宏
    analyzer.add_ast_properties_macros()
    
    # 如果指定了输出文件，所有类生成到一个文件
    if output:
        code = generate_code(analyzer, add_typedefs)
        output_results(code, output, header_files)
    else:
        # 没有指定输出文件，为每个头文件生成单独的 .rtti.cpp 文件
        for header_file in header_files:
            header_path = Path(header_file)
            # 找出这个头文件中定义的类
            classes_in_file = extract_classes_with_ast_object(header_file) if ast_object else None
            
            # 如果知道哪些类在这个文件中，只生成这些类的代码
            if classes_in_file:
                # 创建一个临时的分析器结果，只包含当前文件中的类
                temp_classes = {cls_name: analyzer.classes[cls_name] 
                               for cls_name in classes_in_file 
                               if cls_name in analyzer.classes}
                
                # 生成单个文件的代码
                code = []
                for class_name, class_info in temp_classes.items():
                    class_code = analyzer._generate_class_init(class_info)
                    code.append(class_code)
                
                code_str = "\n\n".join(code)
                # 添加typedef映射（调试用）
                if add_typedefs and hasattr(analyzer, 'typedefs'):
                    typedef_code = "\n\n// typedef映射:\n"
                    for typedef, actual in analyzer.typedefs.items():
                        typedef_code += f"//   {typedef} -> {actual}\n"
                    code_str = typedef_code + code_str
                
                output_file = header_path.with_suffix('.rtti.cpp')
                # 输出结果，使用当前头文件作为包含文件
                output_path = Path(output_file)
                output_path.parent.mkdir(parents=True, exist_ok=True)
                header_file_name = header_path.name
                
                with open(output_path, 'w', encoding='utf-8') as f:
                    f.write(f"#include \"{header_file_name}\"\n\n")
                    f.write("#include \"AstCore/ReflectAPI.hpp\"\n\n")

                    f.write("// 自动生成的属性初始化代码\n")
                    f.write("// 警告: 不要手动修改此文件\n\n")
                    f.write(code_str)
                
                print(f"\n代码已生成到: {output_file}")
            else:
                # 如果不知道哪些类在这个文件中，生成所有类的代码（旧行为）
                code = generate_code(analyzer, add_typedefs)
                output_file = header_path.with_suffix('.rtti.cpp')
                output_results(code, str(output_file), [header_file])

def main():
    """主函数"""
    # 解析命令行参数
    args = parse_args()
    
    # 调用调试运行函数，统一逻辑
    run(
        input_paths=args.input,
        classes=args.classes,
        output=args.output,
        recursive=args.recursive,
        add_typedefs=args.add_typedefs,
        ast_object=args.ast_object
    )


def test():
    run(
        input_paths=[r"src\AstCore\Orbit\State\StateKeplerian.hpp"],
        classes="StateKeplerian",
        output="StateKeplerian.rtti.cpp",
        recursive=False,
        add_typedefs=False
    )

if __name__ == "__main__":
    # test()
    main()