struct CUnityA : CObject {
    int m_value = 0;
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CUnityA, CObject);
};
LO6RS_BEGIN_CLASS(CUnityA, "Unity A")
LO6RS_PROPERTY(m_value, "Value", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_LINK_CLASS(CUnityA)
LO6RS_DEFINE_UNKNOWN_OBJECT(CUnityA, CUnityUnknownA, "Unknown Unity A")
